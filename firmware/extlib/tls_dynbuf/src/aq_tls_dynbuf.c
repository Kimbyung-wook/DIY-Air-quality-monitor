/*
 * SPDX-FileCopyrightText: 2020-2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 aqmon project (modifications)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * mbedTLS 2.28 TLS record buffers on demand (client, TLS over TCP only).
 *
 * Derived from ESP-IDF v4.4.7 (38eeba213a) components/mbedtls/port/dynamic/
 * esp_mbedtls_dynamic_impl.c, esp_ssl_tls.c, esp_ssl_cli.c (CONFIG_MBEDTLS_DYNAMIC_BUFFER).
 * The prebuilt Arduino libmbedtls_2.a is used as is; this file sits in front of it
 * with -Wl,--wrap=<symbol> (list in README.md). Changes from the IDF code:
 *  - Only client contexts over a stream transport are handled. Server and DTLS
 *    contexts go straight to the real functions with their normal 16KB buffers.
 *  - The idle receive buffer keeps the real buffer layout (counter, header), and the
 *    5-byte record header is read into it, not onto the stack. A header that arrives
 *    in pieces is kept across calls, and mbedTLS's in_hdr - in_buf check sees 8.
 *  - The idle send buffer is large enough for one alert record, because mbedTLS sends
 *    some alerts from inside mbedtls_ssl_read (bad MAC, no renegotiation) without
 *    going through a wrapped function.
 *  - Application data is sent with a buffer sized for that write (at most 16KB),
 *    not always the full 16KB. Handshake sends keep the full size (as IDF).
 *  - The receive size comes from the record header, capped at the normal
 *    MBEDTLS_SSL_IN_BUFFER_LEN (a longer header is rejected by mbedTLS anyway).
 *  - A new buffer is allocated before the old one is freed. If allocation fails the
 *    old buffer stays and the call returns MBEDTLS_ERR_SSL_ALLOC_FAILED; shrinking
 *    never fails (the large buffer is kept).
 *  - The BIO receive callback is guarded: a read that would go past the end of the
 *    current receive buffer (e.g. a second, larger record inside one mbedtls_ssl_read)
 *    fails with MBEDTLS_ERR_SSL_BUFFER_TOO_SMALL instead of writing past it.
 *  - Freed buffers are zeroised (they held plaintext).
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "mbedtls/version.h"
#include "mbedtls/platform.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/ssl.h"
#include "mbedtls/ssl_internal.h"

#if defined(ESP_PLATFORM)
#include "esp_log.h"
static const char *TAG = "tls_dynbuf";
#define DYN_LOGE(...) ESP_LOGE(TAG, __VA_ARGS__)
#else
#define DYN_LOGE(...) ((void)0)
#endif

#if MBEDTLS_VERSION_NUMBER < 0x021C0000 || MBEDTLS_VERSION_NUMBER >= 0x03000000
#error "tls_dynbuf is written for mbedTLS 2.28"
#endif
#if defined(MBEDTLS_SSL_VARIABLE_BUFFER_LENGTH)
#error "tls_dynbuf cannot be used with MBEDTLS_SSL_VARIABLE_BUFFER_LENGTH"
#endif

/* ---- buffer with a small header in front -------------------------------------------- */

typedef struct {
    size_t len;
    unsigned char buf[];
} dyn_buf_t;

#define DYN_HEAD ((size_t)offsetof(dyn_buf_t, buf))

/* counter (8) + record header (5) = MBEDTLS_SSL_HEADER_LEN, + IV room (16) = 29 bytes:
 * kept when a buffer is replaced */
#define DYN_PREFIX (MBEDTLS_SSL_HEADER_LEN + 16)

static size_t record_room(size_t content)
{
    return content + MBEDTLS_SSL_HEADER_LEN + MBEDTLS_SSL_COMPRESSION_ADD + MBEDTLS_MAX_IV_LENGTH +
           MBEDTLS_SSL_MAC_ADD + MBEDTLS_SSL_PADDING_ADD;
}

/* idle send buffer: one alert (2 bytes of content) */
#define TX_IDLE_LEN (2 + MBEDTLS_SSL_HEADER_LEN + MBEDTLS_SSL_COMPRESSION_ADD + MBEDTLS_MAX_IV_LENGTH + \
                     MBEDTLS_SSL_MAC_ADD + MBEDTLS_SSL_PADDING_ADD)
/* idle receive buffer: counter + header + IV room */
#define RX_IDLE_LEN DYN_PREFIX

static size_t buf_len(const unsigned char *buf)
{
    const dyn_buf_t *b = (const dyn_buf_t *)(const void *)(buf - DYN_HEAD);
    return b->len;
}

static void buf_free(unsigned char *buf)
{
    if (buf == NULL) {
        return;
    }
    dyn_buf_t *b = (dyn_buf_t *)(void *)(buf - DYN_HEAD);
    mbedtls_platform_zeroize(b, DYN_HEAD + b->len);
    mbedtls_free(b);
}

static unsigned char *buf_alloc(size_t len)
{
    dyn_buf_t *b = mbedtls_calloc(1, DYN_HEAD + len);
    if (b == NULL) {
        DYN_LOGE("alloc %u failed", (unsigned)(DYN_HEAD + len));
        return NULL;
    }
    b->len = len;
    return b->buf;
}

static int is_managed(const mbedtls_ssl_context *ssl)
{
    if (ssl == NULL || ssl->conf == NULL) {
        return 0;
    }
    if (ssl->conf->endpoint != MBEDTLS_SSL_IS_CLIENT) {
        return 0;
    }
#if defined(MBEDTLS_SSL_PROTO_DTLS)
    if (ssl->conf->transport != MBEDTLS_SSL_TRANSPORT_STREAM) {
        return 0;
    }
#endif
    return 1;
}

/* ---- send buffer --------------------------------------------------------------------- */

static void tx_point(mbedtls_ssl_context *ssl, unsigned char *buf, size_t msg_off)
{
    ssl->out_buf = buf;
    ssl->out_ctr = buf;
    ssl->out_hdr = buf + 8;
    ssl->out_len = buf + 11;
    ssl->out_iv = buf + MBEDTLS_SSL_HEADER_LEN;
    ssl->out_msg = buf + msg_off;
}

/* Replace the send buffer with one of new_len bytes, keeping counter, header and the
 * out_msg offset. The caller makes sure no bytes are waiting to be sent. */
static int tx_replace(mbedtls_ssl_context *ssl, size_t new_len)
{
    unsigned char *old = ssl->out_buf;
    size_t msg_off = old ? (size_t)(ssl->out_msg - old) : MBEDTLS_SSL_HEADER_LEN;
    unsigned char *nb = buf_alloc(new_len);
    if (nb == NULL) {
        return MBEDTLS_ERR_SSL_ALLOC_FAILED;
    }
    if (old) {
        size_t keep = buf_len(old);
        if (keep > DYN_PREFIX) {
            keep = DYN_PREFIX;
        }
        memcpy(nb, old, keep);
        buf_free(old);
    }
    tx_point(ssl, nb, msg_off);
    return 0;
}

static int tx_need(mbedtls_ssl_context *ssl, size_t content)
{
    if (ssl->out_left != 0) {
        /* bytes still waiting: mbedTLS only flushes them, nothing new is written */
        return 0;
    }
    if (content > MBEDTLS_SSL_OUT_CONTENT_LEN) {
        content = MBEDTLS_SSL_OUT_CONTENT_LEN;
    }
    size_t need = record_room(content);
    if (ssl->out_buf != NULL && buf_len(ssl->out_buf) >= need) {
        return 0;
    }
    return tx_replace(ssl, need);
}

static void tx_idle(mbedtls_ssl_context *ssl)
{
    if (ssl->out_buf == NULL || ssl->out_left != 0 || buf_len(ssl->out_buf) <= TX_IDLE_LEN) {
        return;
    }
    (void)tx_replace(ssl, TX_IDLE_LEN); /* on failure the large buffer simply stays */
}

/* ---- receive buffer ------------------------------------------------------------------ */

static void rx_point(mbedtls_ssl_context *ssl, unsigned char *buf, size_t msg_off)
{
    ssl->in_buf = buf;
    ssl->in_ctr = buf;
    ssl->in_hdr = buf + 8;
    ssl->in_len = buf + 11;
    ssl->in_iv = buf + MBEDTLS_SSL_HEADER_LEN;
    ssl->in_msg = buf + msg_off;
}

static int rx_replace(mbedtls_ssl_context *ssl, size_t new_len)
{
    unsigned char *old = ssl->in_buf;
    size_t msg_off = old ? (size_t)(ssl->in_msg - old) : MBEDTLS_SSL_HEADER_LEN;
    unsigned char *nb = buf_alloc(new_len);
    if (nb == NULL) {
        return MBEDTLS_ERR_SSL_ALLOC_FAILED;
    }
    if (old) {
        size_t keep = buf_len(old);
        if (keep > DYN_PREFIX) {
            keep = DYN_PREFIX;
        }
        if (keep > new_len) {
            keep = new_len;
        }
        memcpy(nb, old, keep);
        buf_free(old);
    }
    rx_point(ssl, nb, msg_off);
    return 0;
}

/* Before mbedTLS reads a record: read its 5-byte header into the idle buffer, then
 * give the buffer the room that record needs. */
static int rx_need(mbedtls_ssl_context *ssl)
{
    if (ssl->in_buf != NULL && buf_len(ssl->in_buf) > RX_IDLE_LEN) {
        return 0; /* a record (or part of one) is already held */
    }
    if (ssl->in_buf == NULL) {
        int r = rx_replace(ssl, RX_IDLE_LEN);
        if (r != 0) {
            return r;
        }
        ssl->in_left = 0;
    }

    int ret = mbedtls_ssl_fetch_input(ssl, mbedtls_ssl_in_hdr_len(ssl));
    if (ret != 0) {
        return ret; /* timeout / want-read keeps the bytes read so far in in_left */
    }

    size_t body = ((size_t)ssl->in_len[0] << 8) | ssl->in_len[1];
    size_t need = record_room(body);
    if (need > MBEDTLS_SSL_IN_BUFFER_LEN) {
        need = MBEDTLS_SSL_IN_BUFFER_LEN;
    }
    size_t in_left = ssl->in_left;
    ret = rx_replace(ssl, need);
    if (ret != 0) {
        return ret;
    }
    ssl->in_left = in_left;
    /* as IDF: mbedTLS sets these again when it parses the record; zero marks
     * "nothing parsed yet", which keeps a half-read record from being freed */
    ssl->in_msgtype = 0;
    ssl->in_msglen = 0;
    return 0;
}

/* After mbedTLS has used a record: go back to the idle buffer (IDF free_rx_buffer rules).
 * The read wrapper calls it only when no application data is left (in_msglen == 0). */
static void rx_idle(mbedtls_ssl_context *ssl)
{
    if (ssl->in_buf == NULL || buf_len(ssl->in_buf) <= RX_IDLE_LEN) {
        return;
    }
    if (ssl->in_hslen && ssl->in_hslen < ssl->in_msglen) {
        return; /* more handshake messages in this record */
    }
    if (ssl->in_msgtype == 0) {
        return; /* record not parsed yet (half read) */
    }
    if (rx_replace(ssl, RX_IDLE_LEN) != 0) {
        return; /* keep the large buffer */
    }
    ssl->in_msgtype = 0;
    ssl->in_msglen = 0;
    ssl->in_left = 0;
}

/* ---- BIO guard ----------------------------------------------------------------------- */

typedef struct {
    uint32_t magic;
    mbedtls_ssl_context *ssl;
    void *p_bio;
    mbedtls_ssl_send_t *f_send;
    mbedtls_ssl_recv_t *f_recv;
    mbedtls_ssl_recv_timeout_t *f_recv_timeout;
} dyn_bio_t;

#define DYN_BIO_MAGIC 0x41514442u /* "AQDB" */

static int rx_fits(const mbedtls_ssl_context *ssl, const unsigned char *buf, size_t len)
{
    if (ssl->in_buf == NULL) {
        return 1;
    }
    const unsigned char *end = ssl->in_buf + buf_len(ssl->in_buf);
    if (buf < ssl->in_buf || buf > end) {
        return 1; /* not our buffer */
    }
    return len <= (size_t)(end - buf);
}

static int guard_send(void *ctx, const unsigned char *buf, size_t len)
{
    dyn_bio_t *g = ctx;
    return g->f_send(g->p_bio, buf, len);
}

static int guard_recv(void *ctx, unsigned char *buf, size_t len)
{
    dyn_bio_t *g = ctx;
    if (!rx_fits(g->ssl, buf, len)) {
        DYN_LOGE("record larger than buffer");
        return MBEDTLS_ERR_SSL_BUFFER_TOO_SMALL;
    }
    return g->f_recv(g->p_bio, buf, len);
}

static int guard_recv_timeout(void *ctx, unsigned char *buf, size_t len, uint32_t timeout)
{
    dyn_bio_t *g = ctx;
    if (!rx_fits(g->ssl, buf, len)) {
        DYN_LOGE("record larger than buffer");
        return MBEDTLS_ERR_SSL_BUFFER_TOO_SMALL;
    }
    return g->f_recv_timeout(g->p_bio, buf, len, timeout);
}

static dyn_bio_t *bio_of(const mbedtls_ssl_context *ssl)
{
    dyn_bio_t *g = ssl->p_bio;
    if (g == NULL || g->magic != DYN_BIO_MAGIC || g->ssl != ssl) {
        return NULL;
    }
    if (ssl->f_recv != guard_recv && ssl->f_recv_timeout != guard_recv_timeout && ssl->f_send != guard_send) {
        return NULL;
    }
    return g;
}

/* ---- wrapped functions --------------------------------------------------------------- */

int __real_mbedtls_ssl_setup(mbedtls_ssl_context *ssl, const mbedtls_ssl_config *conf);
void __real_mbedtls_ssl_free(mbedtls_ssl_context *ssl);
int __real_mbedtls_ssl_session_reset(mbedtls_ssl_context *ssl);
int __real_mbedtls_ssl_read(mbedtls_ssl_context *ssl, unsigned char *buf, size_t len);
int __real_mbedtls_ssl_write(mbedtls_ssl_context *ssl, const unsigned char *buf, size_t len);
int __real_mbedtls_ssl_send_alert_message(mbedtls_ssl_context *ssl, unsigned char level, unsigned char message);
int __real_mbedtls_ssl_close_notify(mbedtls_ssl_context *ssl);
int __real_mbedtls_ssl_handshake_client_step(mbedtls_ssl_context *ssl);
void __real_mbedtls_ssl_set_bio(mbedtls_ssl_context *ssl, void *p_bio, mbedtls_ssl_send_t *f_send,
                                mbedtls_ssl_recv_t *f_recv, mbedtls_ssl_recv_timeout_t *f_recv_timeout);

int __wrap_mbedtls_ssl_setup(mbedtls_ssl_context *ssl, const mbedtls_ssl_config *conf);
void __wrap_mbedtls_ssl_free(mbedtls_ssl_context *ssl);
int __wrap_mbedtls_ssl_session_reset(mbedtls_ssl_context *ssl);
int __wrap_mbedtls_ssl_read(mbedtls_ssl_context *ssl, unsigned char *buf, size_t len);
int __wrap_mbedtls_ssl_write(mbedtls_ssl_context *ssl, const unsigned char *buf, size_t len);
int __wrap_mbedtls_ssl_send_alert_message(mbedtls_ssl_context *ssl, unsigned char level, unsigned char message);
int __wrap_mbedtls_ssl_close_notify(mbedtls_ssl_context *ssl);
int __wrap_mbedtls_ssl_handshake_client_step(mbedtls_ssl_context *ssl);
void __wrap_mbedtls_ssl_set_bio(mbedtls_ssl_context *ssl, void *p_bio, mbedtls_ssl_send_t *f_send,
                                mbedtls_ssl_recv_t *f_recv, mbedtls_ssl_recv_timeout_t *f_recv_timeout);

/* Swap the two plain 16KB buffers the real setup/reset made for small idle ones. */
static int shrink_plain(mbedtls_ssl_context *ssl)
{
    unsigned char *ib = buf_alloc(RX_IDLE_LEN);
    unsigned char *ob = buf_alloc(TX_IDLE_LEN);
    if (ib == NULL || ob == NULL) {
        buf_free(ib);
        buf_free(ob);
        return MBEDTLS_ERR_SSL_ALLOC_FAILED;
    }
    size_t in_off = (size_t)(ssl->in_msg - ssl->in_buf);
    size_t out_off = (size_t)(ssl->out_msg - ssl->out_buf);
    memcpy(ib, ssl->in_buf, RX_IDLE_LEN);
    memcpy(ob, ssl->out_buf, DYN_PREFIX);
    mbedtls_platform_zeroize(ssl->in_buf, MBEDTLS_SSL_IN_BUFFER_LEN);
    mbedtls_platform_zeroize(ssl->out_buf, MBEDTLS_SSL_OUT_BUFFER_LEN);
    mbedtls_free(ssl->in_buf);
    mbedtls_free(ssl->out_buf);
    rx_point(ssl, ib, in_off);
    tx_point(ssl, ob, out_off);
    return 0;
}

int __wrap_mbedtls_ssl_setup(mbedtls_ssl_context *ssl, const mbedtls_ssl_config *conf)
{
    int ret = __real_mbedtls_ssl_setup(ssl, conf);
    if (ret != 0 || !is_managed(ssl)) {
        return ret;
    }
    ret = shrink_plain(ssl);
    if (ret != 0) {
        /* leave the context as after a failed real setup: freeable, nothing allocated */
        __real_mbedtls_ssl_free(ssl);
        return ret;
    }
    return 0;
}

void __wrap_mbedtls_ssl_free(mbedtls_ssl_context *ssl)
{
    if (ssl == NULL) {
        return;
    }
    dyn_bio_t *g = bio_of(ssl);
    if (g != NULL) {
        mbedtls_platform_zeroize(g, sizeof(*g));
        mbedtls_free(g);
        ssl->p_bio = NULL;
    }
    if (is_managed(ssl)) {
        buf_free(ssl->in_buf);
        buf_free(ssl->out_buf);
        ssl->in_buf = NULL;
        ssl->out_buf = NULL;
    }
    __real_mbedtls_ssl_free(ssl);
}

/* The real reset clears both buffers with their full 16KB length: give it full-size
 * plain buffers, then go back to the idle ones (as IDF). */
int __wrap_mbedtls_ssl_session_reset(mbedtls_ssl_context *ssl)
{
    if (!is_managed(ssl)) {
        return __real_mbedtls_ssl_session_reset(ssl);
    }
    unsigned char *ib = mbedtls_calloc(1, MBEDTLS_SSL_IN_BUFFER_LEN);
    unsigned char *ob = mbedtls_calloc(1, MBEDTLS_SSL_OUT_BUFFER_LEN);
    if (ib == NULL || ob == NULL) {
        mbedtls_free(ib);
        mbedtls_free(ob);
        return MBEDTLS_ERR_SSL_ALLOC_FAILED;
    }
    buf_free(ssl->in_buf);
    buf_free(ssl->out_buf);
    ssl->in_buf = ib;
    ssl->out_buf = ob;
    mbedtls_ssl_reset_in_out_pointers(ssl);
    int ret = __real_mbedtls_ssl_session_reset(ssl);
    int r2 = shrink_plain(ssl);
    if (ret == 0 && r2 != 0) {
        /* still usable with the full buffers? No: other wrappers expect our header.
         * Report the failure; the caller frees the context. */
        ret = r2;
    }
    if (r2 != 0) {
        /* full plain buffers remain; free them here so ssl_free sees none */
        mbedtls_platform_zeroize(ssl->in_buf, MBEDTLS_SSL_IN_BUFFER_LEN);
        mbedtls_platform_zeroize(ssl->out_buf, MBEDTLS_SSL_OUT_BUFFER_LEN);
        mbedtls_free(ssl->in_buf);
        mbedtls_free(ssl->out_buf);
        ssl->in_buf = NULL;
        ssl->out_buf = NULL;
    }
    return ret;
}

void __wrap_mbedtls_ssl_set_bio(mbedtls_ssl_context *ssl, void *p_bio, mbedtls_ssl_send_t *f_send,
                                mbedtls_ssl_recv_t *f_recv, mbedtls_ssl_recv_timeout_t *f_recv_timeout)
{
    if (!is_managed(ssl)) {
        __real_mbedtls_ssl_set_bio(ssl, p_bio, f_send, f_recv, f_recv_timeout);
        return;
    }
    dyn_bio_t *g = bio_of(ssl);
    if (g == NULL) {
        g = mbedtls_calloc(1, sizeof(*g));
    }
    if (g == NULL) {
        /* no guard; buffers still work, an oversized second record would not be caught */
        DYN_LOGE("bio guard alloc failed");
        __real_mbedtls_ssl_set_bio(ssl, p_bio, f_send, f_recv, f_recv_timeout);
        return;
    }
    g->magic = DYN_BIO_MAGIC;
    g->ssl = ssl;
    g->p_bio = p_bio;
    g->f_send = f_send;
    g->f_recv = f_recv;
    g->f_recv_timeout = f_recv_timeout;
    __real_mbedtls_ssl_set_bio(ssl, g, f_send ? guard_send : NULL, f_recv ? guard_recv : NULL,
                               f_recv_timeout ? guard_recv_timeout : NULL);
}

/* mbedtls_ssl_read/write run the handshake first if it is not over. Do that here, so
 * the buffers are sized after the handshake steps have shrunk them. */
static int finish_handshake(mbedtls_ssl_context *ssl)
{
    if (ssl->state == MBEDTLS_SSL_HANDSHAKE_OVER) {
        return 0;
    }
    return mbedtls_ssl_handshake(ssl);
}

int __wrap_mbedtls_ssl_write(mbedtls_ssl_context *ssl, const unsigned char *buf, size_t len)
{
    if (!is_managed(ssl)) {
        return __real_mbedtls_ssl_write(ssl, buf, len);
    }
    int ret = finish_handshake(ssl);
    if (ret != 0) {
        return ret;
    }
    ret = tx_need(ssl, len);
    if (ret != 0) {
        return ret;
    }
    ret = __real_mbedtls_ssl_write(ssl, buf, len);
    tx_idle(ssl);
    return ret;
}

int __wrap_mbedtls_ssl_read(mbedtls_ssl_context *ssl, unsigned char *buf, size_t len)
{
    if (!is_managed(ssl)) {
        return __real_mbedtls_ssl_read(ssl, buf, len);
    }
    int ret = finish_handshake(ssl);
    if (ret != 0) {
        return ret;
    }
    ret = rx_need(ssl);
    if (ret == MBEDTLS_ERR_SSL_CONN_EOF) {
        return 0; /* as mbedtls_ssl_read */
    }
    if (ret != 0) {
        return ret;
    }
    ret = __real_mbedtls_ssl_read(ssl, buf, len);
    if (ssl->in_msglen == 0) {
        rx_idle(ssl);
    }
    tx_idle(ssl); /* an alert sent from inside read used the idle buffer; nothing to grow back */
    return ret;
}

int __wrap_mbedtls_ssl_send_alert_message(mbedtls_ssl_context *ssl, unsigned char level, unsigned char message)
{
    if (!is_managed(ssl)) {
        return __real_mbedtls_ssl_send_alert_message(ssl, level, message);
    }
    int ret = tx_need(ssl, 2);
    if (ret != 0) {
        return ret;
    }
    ret = __real_mbedtls_ssl_send_alert_message(ssl, level, message);
    /* inside a handshake step the step wrapper shrinks afterwards */
    if (ssl->handshake == NULL) {
        tx_idle(ssl);
    }
    return ret;
}

int __wrap_mbedtls_ssl_close_notify(mbedtls_ssl_context *ssl)
{
    if (!is_managed(ssl)) {
        return __real_mbedtls_ssl_close_notify(ssl);
    }
    int ret = tx_need(ssl, 2);
    if (ret != 0) {
        return ret;
    }
    ret = __real_mbedtls_ssl_close_notify(ssl);
    tx_idle(ssl);
    return ret;
}

/* Handshake: as IDF esp_ssl_cli.c manage_resource(), per state. Receive states get a
 * buffer sized from the record header; send states get the full size. */
static int hs_before(mbedtls_ssl_context *ssl)
{
    if (ssl->state == MBEDTLS_SSL_HANDSHAKE_OVER || ssl->handshake == NULL) {
        return 0;
    }
    switch (ssl->state) {
    case MBEDTLS_SSL_CLIENT_HELLO:
    case MBEDTLS_SSL_CLIENT_KEY_EXCHANGE:
    case MBEDTLS_SSL_CERTIFICATE_VERIFY:
    case MBEDTLS_SSL_CLIENT_CHANGE_CIPHER_SPEC:
    case MBEDTLS_SSL_CLIENT_FINISHED:
        return tx_need(ssl, MBEDTLS_SSL_OUT_CONTENT_LEN);
    case MBEDTLS_SSL_CLIENT_CERTIFICATE: {
        /* the client certificate chain may be longer than one record's content */
        size_t need = 3;
        const mbedtls_ssl_key_cert *kc = ssl->conf->key_cert;
        for (; kc != NULL && kc->cert != NULL; kc = kc->next) {
            for (const mbedtls_x509_crt *c = kc->cert; c != NULL; c = c->next) {
                need += c->raw.len + 3;
            }
        }
        if (need < MBEDTLS_SSL_OUT_CONTENT_LEN) {
            need = MBEDTLS_SSL_OUT_CONTENT_LEN;
        }
        return tx_need(ssl, need);
    }
    case MBEDTLS_SSL_SERVER_HELLO:
    case MBEDTLS_SSL_SERVER_CERTIFICATE:
    case MBEDTLS_SSL_SERVER_KEY_EXCHANGE:
#if defined(MBEDTLS_SSL_SESSION_TICKETS)
    case MBEDTLS_SSL_SERVER_NEW_SESSION_TICKET:
#endif
    case MBEDTLS_SSL_SERVER_CHANGE_CIPHER_SPEC:
    case MBEDTLS_SSL_SERVER_FINISHED:
        return rx_need(ssl);
    case MBEDTLS_SSL_CERTIFICATE_REQUEST:
    case MBEDTLS_SSL_SERVER_HELLO_DONE:
        if (!ssl->keep_current_message) {
            return rx_need(ssl);
        }
        return 0;
    default:
        return 0;
    }
}

static void hs_after(mbedtls_ssl_context *ssl, int prev_state)
{
    if (ssl->out_left == 0) {
        tx_idle(ssl);
    }
    switch (prev_state) {
    case MBEDTLS_SSL_SERVER_HELLO:
    case MBEDTLS_SSL_SERVER_CERTIFICATE:
#if defined(MBEDTLS_SSL_SESSION_TICKETS)
    case MBEDTLS_SSL_SERVER_NEW_SESSION_TICKET:
#endif
    case MBEDTLS_SSL_SERVER_CHANGE_CIPHER_SPEC:
    case MBEDTLS_SSL_SERVER_FINISHED:
    case MBEDTLS_SSL_SERVER_HELLO_DONE:
        rx_idle(ssl);
        break;
    case MBEDTLS_SSL_SERVER_KEY_EXCHANGE:
    case MBEDTLS_SSL_CERTIFICATE_REQUEST:
        if (!ssl->keep_current_message) {
            rx_idle(ssl);
        }
        break;
    default:
        break;
    }
}

int __wrap_mbedtls_ssl_handshake_client_step(mbedtls_ssl_context *ssl)
{
    if (!is_managed(ssl)) {
        return __real_mbedtls_ssl_handshake_client_step(ssl);
    }
    int prev_state = ssl->state;
    int ret = hs_before(ssl);
    if (ret != 0) {
        return ret;
    }
    ret = __real_mbedtls_ssl_handshake_client_step(ssl);
    if (ret != 0) {
        return ret; /* buffers stay as they are; a retry (want-read) continues with them */
    }
    hs_after(ssl, prev_state);
    return 0;
}
