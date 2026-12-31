# tls_dynbuf — TLS record buffers only when needed (DEC-NET-15)

Request (user 2026-12-29): "암호화 통신을 위한 버퍼도 줄여줘. 만약에 버퍼보다 큰 데이터를 받으면 임시적으로 버퍼를 키워서 받을 수 있게"

- mbedTLS 2.28 normally keeps two 16KB record buffers (receive and send) per connection for its whole lifetime (about 33KB).
- This library keeps a 29-byte receive buffer and a 335-byte send buffer while idle:
  - Receive: it reads the 5-byte record header, allocates exactly that record's size, and frees it once the record has been used.
  - Send: it allocates for that write only, at most 16KB.
- If memory runs out, the call returns `MBEDTLS_ERR_SSL_ALLOC_FAILED`. Only the connection fails, then the SDK reconnects. No reboot and no hang.
- Only client connections over TCP are handled. Server and DTLS connections run unchanged, with 16KB buffers.

## Source and license

- Origin: ESP-IDF **v4.4.7** (`38eeba213a`), the version in the Arduino-ESP32 2.0.17 framework (`tools/sdk/versions.txt`).
  - Files: `components/mbedtls/port/dynamic/esp_mbedtls_dynamic_impl.c`, `esp_ssl_tls.c`, `esp_ssl_cli.c`.
  - IDF's implementation of `CONFIG_MBEDTLS_DYNAMIC_BUFFER`.
  - Taken only from the official espressif/esp-idf repository at that tag.
- License: Apache-2.0. The SPDX header in `src/aq_tls_dynbuf.c` keeps the Espressif copyright and marks our changes. The license text is in `../stdk24/LICENSE`, which is the same Apache-2.0.
- mbedTLS: 2.28.7, espressif/mbedtls `2b8e772fc1`, which is the IDF v4.4.7 submodule. The prebuilt `libmbedtls_2.a` is used as is.

## How it links

- The wrapper sits in front of the prebuilt library with `-Wl,--wrap`, set in `platformio.ini` `[aq] direct_flags` (used by `env:esp32`). That list and this one must stay identical:
  - `mbedtls_ssl_setup`, `mbedtls_ssl_free`, `mbedtls_ssl_session_reset`, `mbedtls_ssl_set_bio`
  - `mbedtls_ssl_read`, `mbedtls_ssl_write`, `mbedtls_ssl_send_alert_message`, `mbedtls_ssl_close_notify`
  - `mbedtls_ssl_handshake_client_step`: defined in `ssl_cli.c.obj`, called from `ssl_tls.c.obj` (checked with nm), so the wrap applies.
- Checked in the built ELF (2026-12-29):
  - `port_net_connect`, `port_net_read` and `port_net_write` call `__wrap_*`.
  - Inside the prebuilt library, `mbedtls_ssl_handshake_step` → `__wrap_mbedtls_ssl_handshake_client_step`, and `mbedtls_ssl_handshake_client_step` → `__wrap_mbedtls_ssl_send_alert_message` (literal values checked).
- Struct layout does not change:
  - IDF's `esp_config.h` has nothing that depends on `CONFIG_MBEDTLS_DYNAMIC_BUFFER`. The option only adds sources and `--wrap`, and turns on `ASYMMETRIC_CONTENT_LEN` (IN = OUT = 16384, the same as now).
  - Our file is compiled with the framework's own `sdkconfig.h` and `esp_config.h`.
  - The build stops with `#error` if `MBEDTLS_SSL_VARIABLE_BUFFER_LENGTH` is set.
- IDF limits the option to builds without DTLS. The Arduino build has DTLS compiled in, so DTLS contexts are passed straight through instead.

## Differences from IDF

| | IDF v4.4.7 | Here | Why |
|---|---|---|---|
| Which connections | All | Client + TCP only | Server and DTLS keep their normal path |
| `setup` | Reimplements `ssl_handshake_init` | Calls the real setup, then swaps in small buffers | Avoids copying mbedTLS's static internals (struct and config must match exactly) |
| Header read | 5-byte stack array | Into the idle receive buffer (same layout) | Bytes read before a timeout are kept. mbedTLS's `in_hdr - in_buf` check also gets a normal value |
| Idle send buffer | 29 bytes | One alert record (335 bytes) | mbedTLS sends some alerts from inside `mbedtls_ssl_read` without a wrapper (bad MAC, no renegotiation) |
| Application data send | Always 16KB | That write's size (max 16KB) | Writes are small (MQTT), so the peak drops |
| Receive size | Record header length | Same, capped at `MBEDTLS_SSL_IN_BUFFER_LEN` | mbedTLS rejects longer records anyway |
| Allocation order | Free old, then allocate | Allocate new, then free old | On failure the old buffer stays (no NULL pointer). Shrinking never fails |
| Second record within one read | No check | Guard in the BIO receive callback: `BUFFER_TOO_SMALL` instead of writing past the buffer | mbedTLS loops on an empty record or a warning alert, sizes are checked only against constants |
| Freed buffers | Not cleared | Zeroized | They held plaintext |
| Before read/write | — | Finishes the handshake first | So the handshake steps size the buffers |

- Handshake sends keep the full 16KB, as in IDF: ClientHello and the other handshake messages are bounds-checked by mbedTLS only against constants.
- Not done:
  - CA free inside the wrapper (`DYNAMIC_FREE_CA_CERT`): a config shared by several connections would break.
  - `DYNAMIC_FREE_CONFIG_DATA`: no client key or DHM here.
  - Instead, the port (`port_net_mbedtls.c`, `AQ_TLS_DYNBUF`) releases only its own connection's CA and the server certificate chain, after the handshake and after `verify_result == 0`.
    - Each reconnect parses the CA again, and renegotiation is off.
    - The port no longer has the peer certificate: its debug print (`STDK_IOT_CORE_TLS_DEBUG`) comes before the release, so it is unaffected.

## PC test (`hosttest/`)

- Run with `sh hosttest/run.sh` (MinGW gcc, git, openssl, python 3). Work files go in `hosttest/work/` (gitignored).
- What it uses:
  - mbedTLS 2.28.7, built on the PC.
  - A local Python TLS 1.2 server, using `SSLObject` so the TCP split of each record can be controlled.
  - A throwaway RSA chain made by openssl on each run: root 4096 → intermediate → leaf, about 1.9KB of certificates sent.
  - The same settings as the port: VERIFY_REQUIRED, the port's cipher list, and `set_bio(send, NULL, recv_timeout)`.
- What it checks:
  - Single records of 1 B, 100 B, 4K, 8K and 16K; a 16K record read 7 bytes at a time.
  - Records arriving together: 5 × 3000 B in one TCP send, and 3 × 16K.
  - Split records: one record in 1–3 byte TCP pieces, and a header split across a read timeout.
  - Sends of 10 B, 1000 B, 16K and 40000 B.
  - Allocation failure on a big receive and a big send: `ALLOC_FAILED`, then the same connection writes again once memory is back.
  - Each of the wrapper's 39 allocations failed in turn (connect + receive + send + close): no crash, no leak.
  - A server certificate from another CA: the handshake fails.
- Not tested:
  - The second-record guard firing (encrypted records can't be forged in this test).
  - ESP32 hardware bignum and AES.
  - The real Samsung server.
- Failing allocations inside mbedTLS itself (the PC build's RSA bignum) segfaults even without this library, an existing mbedTLS 2.28 issue. That is why the sweep fails only the wrapper's own allocations.

PC heap (mbedTLS heap only, context structs not included):

| | Without | With tls_dynbuf |
|---|---|---|
| Handshake peak | 51,144 | 38,473 |
| Just after connecting | 41,856 | 8,818 |
| + CA and server cert released (port) | 35,368 | 2,330 |
| Receiving a 4K / 16K record | +0 | +4,457 / +16,721 (back to idle afterwards) |
| Sending 1000 B / 16K | +0 | +1,337 / +16,721 |
