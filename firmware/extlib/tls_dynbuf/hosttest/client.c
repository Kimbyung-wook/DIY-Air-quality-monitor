/* Host test for extlib/tls_dynbuf: mbedTLS 2.28.7 client against server.py on 127.0.0.1. */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mbedtls/platform.h"
#include "mbedtls/ssl.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/error.h"

/* ---- counting allocator -------------------------------------------------------- */
static long g_cur, g_peak, g_count;
static long g_fail_at = -1;       /* fail the N-th allocation (counted from arm) */
static long g_fail_over = -1;     /* fail allocations of at least this many bytes */
static long g_fails;

typedef struct { size_t n; size_t pad; } hdr_t;

static void *t_calloc(size_t n, size_t sz)
{
    size_t total = n * sz;
    g_count++;
    if ((g_fail_at >= 0 && g_count == g_fail_at) || (g_fail_over >= 0 && (long)total >= g_fail_over)) {
        g_fails++;
        return NULL;
    }
    hdr_t *h = calloc(1, sizeof(hdr_t) + total);
    if (!h) return NULL;
    h->n = total;
    g_cur += total;
    if (g_cur > g_peak) g_peak = g_cur;
    return h + 1;
}
/* wrapper's own allocations (dyn.o is built with -include testhook.h) */
static long g_dyn_count, g_dyn_fail_at = -1, g_dyn_fails;
void *dyn_test_calloc(size_t n, size_t sz)
{
    g_dyn_count++;
    if (g_dyn_fail_at >= 0 && g_dyn_count == g_dyn_fail_at) { g_dyn_fails++; return NULL; }
    return t_calloc(n, sz);
}
static void t_free(void *p)
{
    if (!p) return;
    hdr_t *h = (hdr_t *)p - 1;
    g_cur -= h->n;
    free(h);
}

/* ---- socket BIO ---------------------------------------------------------------- */
static int bio_send(void *ctx, const unsigned char *buf, size_t len)
{
    SOCKET s = *(SOCKET *)ctx;
    int r = send(s, (const char *)buf, (int)len, 0);
    return r < 0 ? MBEDTLS_ERR_SSL_INTERNAL_ERROR : r;
}
static int bio_recv_timeout(void *ctx, unsigned char *buf, size_t len, uint32_t ms)
{
    SOCKET s = *(SOCKET *)ctx;
    fd_set fs; FD_ZERO(&fs); FD_SET(s, &fs);
    struct timeval tv = { (long)(ms / 1000), (long)((ms % 1000) * 1000) };
    int r = select(0, &fs, NULL, NULL, ms ? &tv : NULL);
    if (r == 0) return MBEDTLS_ERR_SSL_TIMEOUT;
    if (r < 0) return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    r = recv(s, (char *)buf, (int)len, 0);
    if (r == 0) return MBEDTLS_ERR_SSL_CONN_EOF;
    return r < 0 ? MBEDTLS_ERR_SSL_INTERNAL_ERROR : r;
}

static const int suites[] = { MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384, MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256, MBEDTLS_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256, 0 };

typedef struct {
    SOCKET s;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_entropy_context ent;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_x509_crt ca;
} conn_t;

static int g_port = 4433;
static const char *g_ca = "certs/root.pem";

static void conn_free(conn_t *c)
{
    if (c->s != INVALID_SOCKET) closesocket(c->s);
    mbedtls_x509_crt_free(&c->ca);
    mbedtls_ssl_free(&c->ssl);
    mbedtls_ssl_config_free(&c->conf);
    mbedtls_ctr_drbg_free(&c->drbg);
    mbedtls_entropy_free(&c->ent);
}

static void err(const char *what, int ret)
{
    char b[160]; mbedtls_strerror(ret, b, sizeof b);
    printf("  %s: -0x%04X %s\n", what, -ret, b);
}

/* port-like connect; returns 0 or mbedtls error */
static int conn_open(conn_t *c, int release_certs)
{
    memset(c, 0, sizeof *c);
    c->s = INVALID_SOCKET;
    mbedtls_ssl_init(&c->ssl); mbedtls_ssl_config_init(&c->conf);
    mbedtls_ctr_drbg_init(&c->drbg); mbedtls_entropy_init(&c->ent); mbedtls_x509_crt_init(&c->ca);
    int ret = mbedtls_ctr_drbg_seed(&c->drbg, mbedtls_entropy_func, &c->ent, (const unsigned char *)"t", 1);
    if (ret) return ret;
    if ((ret = mbedtls_x509_crt_parse_file(&c->ca, g_ca)) != 0) return ret;
    c->s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons((u_short)g_port); a.sin_addr.s_addr = htonl(0x7f000001);
    if (connect(c->s, (struct sockaddr *)&a, sizeof a) != 0) return -1;
    mbedtls_ssl_config_defaults(&c->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    mbedtls_ssl_conf_ciphersuites(&c->conf, suites);
    mbedtls_ssl_conf_authmode(&c->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&c->conf, &c->ca, NULL);
    mbedtls_ssl_conf_rng(&c->conf, mbedtls_ctr_drbg_random, &c->drbg);
    mbedtls_ssl_conf_read_timeout(&c->conf, 5000);
    if ((ret = mbedtls_ssl_setup(&c->ssl, &c->conf)) != 0) return ret;
    if ((ret = mbedtls_ssl_set_hostname(&c->ssl, "localhost")) != 0) return ret;
    mbedtls_ssl_set_bio(&c->ssl, &c->s, bio_send, NULL, bio_recv_timeout);
    while ((ret = mbedtls_ssl_handshake(&c->ssl)) != 0) {
        if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) return ret;
    }
    if ((ret = (int)mbedtls_ssl_get_verify_result(&c->ssl)) != 0) return -2;
    if (release_certs) { /* as the port with AQ_TLS_DYNBUF */
        mbedtls_ssl_conf_ca_chain(&c->conf, NULL, NULL);
        mbedtls_x509_crt_free(&c->ca);
        if (c->ssl.session && c->ssl.session->peer_cert) {
            mbedtls_x509_crt_free(c->ssl.session->peer_cert);
            mbedtls_free(c->ssl.session->peer_cert);
            c->ssl.session->peer_cert = NULL;
        }
    }
    return 0;
}

static int write_all(conn_t *c, const unsigned char *b, size_t n)
{
    size_t off = 0;
    while (off < n) {
        int r = mbedtls_ssl_write(&c->ssl, b + off, n - off);
        if (r == MBEDTLS_ERR_SSL_WANT_WRITE || r == MBEDTLS_ERR_SSL_WANT_READ) continue;
        if (r < 0) return r;
        off += (size_t)r;
    }
    return 0;
}

static int cmd(conn_t *c, const char *s) { return write_all(c, (const unsigned char *)s, strlen(s)); }

/* read exactly n pattern bytes (i % 251), in reads of at most chunk bytes */
static int read_pattern(conn_t *c, size_t n, size_t chunk, long *peak)
{
    static unsigned char b[70000];
    size_t got = 0;
    while (got < n) {
        size_t want = n - got; if (want > chunk) want = chunk;
        int r = mbedtls_ssl_read(&c->ssl, b + got, want);
        if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
        if (r <= 0) return r ? r : -3;
        got += (size_t)r;
        if (peak && g_cur > *peak) *peak = g_cur;
    }
    for (size_t i = 0; i < n; i++) if (b[i] != (unsigned char)(i % 251)) { printf("  data mismatch at %u\n", (unsigned)i); return -4; }
    return 0;
}

static int read_line(conn_t *c, char *out, size_t cap)
{
    size_t n = 0;
    while (n + 1 < cap) {
        unsigned char ch;
        int r = mbedtls_ssl_read(&c->ssl, &ch, 1);
        if (r == MBEDTLS_ERR_SSL_WANT_READ) continue;
        if (r <= 0) return r ? r : -3;
        if (ch == '\n') break;
        out[n++] = (char)ch;
    }
    out[n] = 0;
    return 0;
}

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } else { printf("ok: " __VA_ARGS__); printf("\n"); } } while (0)

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w);
    if (argc > 1) g_port = atoi(argv[1]);
    mbedtls_platform_set_calloc_free(t_calloc, t_free);
    conn_t c;
    int ret;
    long base;

    /* 1. connect, sizes */
    g_peak = 0;
    ret = conn_open(&c, 0);
    CHECK(ret == 0, "handshake (VERIFY_REQUIRED, RSA chain leaf+intermediate)");
    if (ret) { err("open", ret); return 1; }
    long hs_peak = g_peak;
    long idle_with_certs = g_cur;
    mbedtls_ssl_conf_ca_chain(&c.conf, NULL, NULL);
    mbedtls_x509_crt_free(&c.ca);
    if (c.ssl.session && c.ssl.session->peer_cert) {
        mbedtls_x509_crt_free(c.ssl.session->peer_cert); mbedtls_free(c.ssl.session->peer_cert); c.ssl.session->peer_cert = NULL;
    }
    base = g_cur;
    printf("heap: handshake peak %ld, connected %ld, after CA+peer cert release %ld\n", hs_peak, idle_with_certs, base);

    /* 2. single records of 1 / 4K / 8K / 16K, read with small and large reads */
    size_t sizes[] = { 1, 100, 4096, 8192, 16384 };
    for (int i = 0; i < 5; i++) {
        char line[64]; long pk = g_cur;
        sprintf(line, "B %u\n", (unsigned)sizes[i]);
        g_peak = g_cur; cmd(&c, line);
        long tx_peak = g_peak - base;
        g_peak = g_cur;
        ret = read_pattern(&c, sizes[i], 70000, &pk);
        CHECK(ret == 0 && g_cur == base, "one record %5u B: data ok, back to idle (rx peak +%ld, tx for command +%ld)", (unsigned)sizes[i], g_peak - base, tx_peak);
        if (ret) err("read", ret);
    }
    /* 3. 16K record read 7 bytes at a time (buffer must stay until all read) */
    cmd(&c, "B 16384\n");
    ret = read_pattern(&c, 16384, 7, NULL);
    CHECK(ret == 0 && g_cur == base, "16K record read in 7-byte reads");
    /* 4. several records in one TCP send */
    cmd(&c, "M 5 3000\n");
    ret = read_pattern(&c, 15000, 70000, NULL);
    CHECK(ret == 0 && g_cur == base, "5 records x 3000 B in one TCP chunk");
    cmd(&c, "M 3 16384\n");
    ret = read_pattern(&c, 3 * 16384, 70000, NULL);
    CHECK(ret == 0 && g_cur == base, "3 records x 16K back to back");
    /* 5. record split into 1..3 byte TCP pieces (header split too) */
    cmd(&c, "S 8192\n");
    ret = read_pattern(&c, 8192, 70000, NULL);
    CHECK(ret == 0 && g_cur == base, "8K record in 1..3 byte TCP pieces");
    /* 6. header arrives after a read timeout: part of header, pause > read timeout */
    mbedtls_ssl_conf_read_timeout(&c.conf, 300);
    cmd(&c, "P 4096\n"); /* server sends 2 header bytes, waits 1 s, sends rest */
    int timeouts = 0;
    for (;;) {
        static unsigned char b[5000];
        ret = mbedtls_ssl_read(&c.ssl, b, sizeof b);
        if (ret == MBEDTLS_ERR_SSL_TIMEOUT) { timeouts++; continue; }
        if (ret > 0) {
            size_t got = (size_t)ret; int okp = 1;
            while (got < 4096) { int r = mbedtls_ssl_read(&c.ssl, b + got, sizeof b - got); if (r == MBEDTLS_ERR_SSL_TIMEOUT) continue; if (r <= 0) { okp = 0; break; } got += (size_t)r; }
            for (size_t i = 0; okp && i < 4096; i++) if (b[i] != (unsigned char)(i % 251)) okp = 0;
            CHECK(okp && timeouts > 0 && g_cur == base, "header split across a read timeout (%d timeouts), data ok", timeouts);
        } else { err("P read", ret); CHECK(0, "header split across read timeout"); }
        break;
    }
    mbedtls_ssl_conf_read_timeout(&c.conf, 5000);
    /* 7. send: 10 B, 1000 B, 16K, 40000 B */
    size_t ws[] = { 10, 1000, 16384, 40000 };
    for (int i = 0; i < 4; i++) {
        static unsigned char b[40000]; char line[64], ans[64];
        for (size_t k = 0; k < ws[i]; k++) b[k] = (unsigned char)(k % 251);
        sprintf(line, "E %u\n", (unsigned)ws[i]); cmd(&c, line);
        g_peak = g_cur;
        ret = write_all(&c, b, ws[i]);
        long tx = g_peak - base;
        if (ret == 0) ret = read_line(&c, ans, sizeof ans);
        char expect[64]; sprintf(expect, "OK %u", (unsigned)ws[i]);
        CHECK(ret == 0 && strcmp(ans, expect) == 0 && g_cur == base, "send %5u B: server got it (tx peak +%ld)", (unsigned)ws[i], tx);
    }
    /* 8. allocation failure on a big record after connect */
    cmd(&c, "B 8192\n");
    g_fail_over = 4000; g_fails = 0;
    ret = read_pattern(&c, 8192, 70000, NULL);
    g_fail_over = -1;
    CHECK(ret == MBEDTLS_ERR_SSL_ALLOC_FAILED && g_fails > 0, "8K record with allocations >= 4000 failing: read returns ALLOC_FAILED (-0x%04X)", -ret);
    long before_free = g_cur;
    conn_free(&c);
    CHECK(g_cur == 0, "after alloc failure: context freed, heap back to 0 (was %ld)", before_free);
    /* 8b. send failure */
    ret = conn_open(&c, 1);
    if (ret == 0) {
        static unsigned char b[9000]; memset(b, 1, sizeof b);
        cmd(&c, "E 9000\n");
        g_fail_over = 4000;
        ret = mbedtls_ssl_write(&c.ssl, b, sizeof b);
        g_fail_over = -1;
        CHECK(ret == MBEDTLS_ERR_SSL_ALLOC_FAILED, "9000 B write with big allocations failing: ALLOC_FAILED (-0x%04X)", -ret);
        ret = mbedtls_ssl_write(&c.ssl, b, sizeof b);
        char ans[64]; if (ret > 0) { write_all(&c, b + ret, sizeof b - ret); ret = read_line(&c, ans, sizeof ans); }
        CHECK(ret == 0 && strcmp(ans, "OK 9000") == 0, "same connection writes again after memory is back");
    }
    conn_free(&c);
    CHECK(g_cur == 0, "heap back to 0");

    /* 9. fail the N-th allocation made by the wrapper during connect + read 5000 + write 3000 */
    int n_ok = 0, n_err = 0, leak = 0;
    long n;
    for (n = 1; n < 400; n++) {
        g_dyn_count = 0; g_dyn_fail_at = n; g_dyn_fails = 0;
        if (getenv("SWEEP_TRACE")) printf("  N=%ld\n", n);
        ret = conn_open(&c, 1);
        if (ret == 0) ret = cmd(&c, "B 5000\n");
        if (ret == 0) ret = read_pattern(&c, 5000, 70000, NULL);
        if (ret == 0) { static unsigned char b[3000]; memset(b, 1, sizeof b); ret = cmd(&c, "E 3000\n"); if (!ret) ret = write_all(&c, b, sizeof b); char ans[32]; if (!ret) ret = read_line(&c, ans, sizeof ans); }
        if (ret == 0) ret = mbedtls_ssl_close_notify(&c.ssl);
        g_dyn_fail_at = -1;
        int failed_once = g_dyn_fails > 0;
        conn_free(&c);
        if (g_cur != 0) { leak++; printf("  leak %ld bytes at N=%ld\n", g_cur, n); g_cur = 0; }
        if (!failed_once) break; /* N past the last wrapper allocation */
        if (ret == 0) n_ok++; else n_err++;
    }
    CHECK(leak == 0 && n_err > 0, "fail each of the wrapper's %ld allocations in turn: %d runs ended in an error, %d recovered, no crash, no leak", n - 1, n_err, n_ok);

    /* 10. wrong CA: handshake must fail */
    g_ca = "certs/other.pem";
    ret = conn_open(&c, 0);
    CHECK(ret == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED, "server cert not from our CA: handshake fails (-0x%04X)", -ret);
    conn_free(&c);
    CHECK(g_cur == 0, "heap back to 0");

    printf("%s (%d failed)\n", fails ? "FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
