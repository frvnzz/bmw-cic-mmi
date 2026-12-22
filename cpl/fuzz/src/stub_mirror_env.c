/* Stand-ins for what ap_mirror.c needs besides the plist, RTSP and FairPlay code: network, NTP, crypto, AES.
 * Deterministic. Every stand-in reads all bytes it is given, so out-of-bounds arguments still show up. */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "ap_internal.h"
#include "mbedtls/aes.h"
#include "fz_mirror_env.h"

struct fz_env fz;

static uint8_t sum(const void *p, size_t n) { const volatile uint8_t *b = p; uint8_t s = 0; for (size_t i = 0; i < n; i++) s += b[i]; return s; }

/* ---- network: fd 10 is the RTSP connection, 30 the accepted mirroring stream ---- */
static int serve(const uint8_t *data, size_t len, size_t *pos, void *buf, size_t cap)
{
    if (*pos >= len)
        return AP_NET_CLOSED;
    size_t n = len - *pos;
    if (n > cap) n = cap;
    if (fz.chunk && n > fz.chunk) n = fz.chunk;
    memcpy(buf, data + *pos, n);
    *pos += n;
    return (int)n;
}
int ap_net_recv(int fd, void *buf, size_t len, int timeout_ms)
{
    (void)timeout_ms;
    if (fd == FZ_CONN_FD) return serve(fz.conn, fz.conn_len, &fz.conn_pos, buf, len);
    if (fd == FZ_STREAM_FD) return serve(fz.stream, fz.stream_len, &fz.stream_pos, buf, len);
    return AP_NET_CLOSED;
}
int ap_net_send_all(int fd, const void *buf, size_t len) { (void)fd; sum(buf, len); return 0; }
int ap_net_tcp_listen(const char *address, int port, int *bound_port) { (void)address; (void)port; if (bound_port) *bound_port = 7100; return FZ_LISTEN_FD; }
int ap_net_accept(int fd, int timeout_ms, struct ap_addr *peer)
{
    (void)timeout_ms;
    if (peer) memset(peer, 0, sizeof *peer);
    if (fd == FZ_LISTEN_FD && fz.accept_stream && !fz.accepted) { fz.accepted = 1; return FZ_STREAM_FD; }
    return -1;
}
int ap_net_udp_open(const char *address, int *bound_port) { (void)address; if (bound_port) *bound_port = 0; return -1; }
int ap_net_recvfrom(int fd, void *buf, size_t len, int timeout_ms, struct ap_addr *from) { (void)fd; (void)buf; (void)len; (void)timeout_ms; (void)from; return AP_NET_TIMEOUT; }
void ap_net_shutdown(int fd) { (void)fd; }
void ap_net_close(int fd) { (void)fd; }
void ap_net_tcp_tune(int fd) { (void)fd; }

/* ---- NTP ---- */
static int ntp_dummy;
struct ap_ntp *ap_ntp_open(const char *bind_address, int *port) { (void)bind_address; if (port) *port = 7010; return (struct ap_ntp *)&ntp_dummy; }
void ap_ntp_start(struct ap_ntp *ntp, const struct ap_addr *peer, int peer_port) { (void)ntp; (void)peer; (void)peer_port; }
void ap_ntp_close(struct ap_ntp *ntp) { (void)ntp; }

/* ---- crypto ---- */
void ap_random(uint8_t *out, size_t len) { for (size_t i = 0; i < len; i++) out[i] = (uint8_t)(i * 37 + 11); }
void ap_sha512(uint8_t out[64], const struct ap_part *parts, size_t nparts)
{
    uint8_t s = 0x55;
    for (size_t i = 0; i < nparts; i++) s ^= sum(parts[i].data, parts[i].len);
    for (int i = 0; i < 64; i++) out[i] = (uint8_t)(s + i);
}
void ap_x25519_generate(uint8_t secret[32], uint8_t public_key[32]) { memset(secret, 7, 32); memset(public_key, 9, 32); }
void ap_x25519_shared(uint8_t shared[32], const uint8_t secret[32], const uint8_t peer[32]) { memset(shared, sum(secret, 32) ^ sum(peer, 32), 32); }
void ap_ed25519_public(uint8_t public_key[32], const uint8_t seed[32]) { memset(public_key, sum(seed, 32), 32); }
void ap_ed25519_sign(uint8_t sig[64], const uint8_t seed[32], const uint8_t *msg, size_t len) { memset(sig, sum(seed, 32) ^ sum(msg, len), 64); }
bool ap_ed25519_verify(const uint8_t sig[64], const uint8_t public_key[32], const uint8_t *msg, size_t len)
{
    sum(sig, 64); sum(public_key, 32); sum(msg, len);
    return fz.verify_ok;
}
void ap_hex(char *out, const uint8_t *data, size_t len)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        out[i * 2] = digits[data[i] >> 4];
        out[i * 2 + 1] = digits[data[i] & 15];
    }
    out[len * 2] = 0;
}
void ap_buf_consume(struct ap_buf *b, size_t len)
{
    if (len >= b->len) {
        b->len = 0;
        return;
    }
    memmove(b->data, b->data + len, b->len - len);
    b->len -= len;
}
void ap_buf_free(struct ap_buf *b)
{
    free(b->data);
    memset(b, 0, sizeof(*b));
}

/* ---- mbedTLS AES ---- */
void mbedtls_aes_init(mbedtls_aes_context *ctx) { memset(ctx, 0, sizeof *ctx); }
void mbedtls_aes_free(mbedtls_aes_context *ctx) { if (ctx) memset(ctx, 0, sizeof *ctx); }
int mbedtls_aes_setkey_enc(mbedtls_aes_context *ctx, const unsigned char *key, unsigned int keybits) { (void)ctx; sum(key, keybits / 8); return 0; }
int mbedtls_aes_setkey_dec(mbedtls_aes_context *ctx, const unsigned char *key, unsigned int keybits) { (void)ctx; sum(key, keybits / 8); return 0; }
int mbedtls_aes_crypt_ecb(mbedtls_aes_context *ctx, int mode, const unsigned char input[16], unsigned char output[16])
{
    (void)ctx; (void)mode;
    for (int i = 0; i < 16; i++) output[i] = input[i] ^ 0x5c;
    return 0;
}
int mbedtls_aes_crypt_cbc(mbedtls_aes_context *ctx, int mode, size_t length, unsigned char iv[16],
                          const unsigned char *input, unsigned char *output)
{
    (void)ctx; (void)mode;
    if (length % 16)
        return MBEDTLS_ERR_AES_INVALID_INPUT_LENGTH;
    for (size_t i = 0; i < length; i++) output[i] = input[i] ^ iv[i % 16];
    return 0;
}
