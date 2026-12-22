/* Deterministic stand-ins for the CarPlay session's sockets, clock, threads, encryption and pairing.
 * The parsing code (session, RTSP, bplist, /info, audio, buffered audio, reorder) is the real one. */
#include <stdlib.h>
#include <string.h>
#include "fz_session_env.h"
#include "ap_internal.h"
#include "ap_crypto.h"
#include "ap_net.h"

struct fz_sess fz;

int fz_pthread_create(pthread_t *t, const pthread_attr_t *attr, void *(*fn)(void *), void *arg)
{
    (void)attr; (void)fn; (void)arg;
    memset(t, 0, sizeof *t);
    return 0;
}
int fz_pthread_join(pthread_t t, void **ret) { (void)t; if (ret) *ret = NULL; return 0; }

/* ---- network ---- */
int ap_net_recv(int fd, void *buf, size_t len, int timeout_ms)
{
    (void)timeout_ms;
    const uint8_t *src; size_t *pos, total, want;
    if (fd == FZ_CTL_FD) { src = fz.ctl; pos = &fz.ctl_pos; total = fz.ctl_len; want = fz.chunk ? fz.chunk : len; }
    else if (fd == FZ_BUF_FD) { src = fz.tcp; pos = &fz.tcp_pos; total = fz.tcp_len; want = len; }
    else return AP_NET_CLOSED;
    if (*pos >= total)
        return AP_NET_CLOSED;
    size_t n = total - *pos;
    if (n > want) n = want;
    if (n > len) n = len;
    memcpy(buf, src + *pos, n);
    *pos += n;
    return (int)n;
}
/* The packet at the head goes to its port; the other port sees a timeout until it is taken. */
int ap_net_recvfrom(int fd, void *buf, size_t len, int timeout_ms, struct ap_addr *from)
{
    (void)timeout_ms;
    if (from) memset(from, 0, sizeof *from);
    if (fd != fz.data_fd && fd != fz.control_fd)
        return AP_NET_CLOSED;
    if (fz.pkt_pos + 2 > fz.pkt_len)
        return fd == fz.data_fd ? AP_NET_CLOSED : AP_NET_TIMEOUT;
    unsigned h = fz.pkt[fz.pkt_pos] | (unsigned)fz.pkt[fz.pkt_pos + 1] << 8;
    int to_control = (h & 0x8000) && fz.control_fd >= 0;
    if ((fd == fz.control_fd) != to_control)
        return AP_NET_TIMEOUT;
    size_t n = h & 0x7fff;
    fz.pkt_pos += 2;
    if (n > fz.pkt_len - fz.pkt_pos) n = fz.pkt_len - fz.pkt_pos;
    size_t copy = n < len ? n : len;
    memcpy(buf, fz.pkt + fz.pkt_pos, copy);
    fz.pkt_pos += n;
    return copy ? (int)copy : AP_NET_TIMEOUT;
}
int ap_net_send_all(int fd, const void *buf, size_t len) { (void)fd; if (len) (void)((volatile const uint8_t *)buf)[len - 1]; return 0; }
int ap_net_sendto(int fd, const void *buf, size_t len, const struct ap_addr *to) { (void)fd; (void)to; if (len) (void)((volatile const uint8_t *)buf)[len - 1]; return (int)len; }
int ap_net_udp_open(const char *address, int *bound_port) { (void)address; if (bound_port) *bound_port = 7100 + fz.next_udp; return FZ_UDP_FD + fz.next_udp++; }
int ap_net_tcp_listen(const char *address, int port, int *bound_port) { (void)address; (void)port; if (bound_port) *bound_port = 7200; return FZ_LISTEN_FD; }
int ap_net_accept(int fd, int timeout_ms, struct ap_addr *peer)
{
    (void)fd; (void)timeout_ms;
    if (peer) memset(peer, 0, sizeof *peer);
    if (fz.tcp && !fz.accepted) { fz.accepted = 1; return FZ_BUF_FD; }
    return -1;
}
void ap_net_close(int fd) { (void)fd; }
void ap_net_shutdown(int fd) { (void)fd; }
void ap_net_tcp_tune(int fd) { (void)fd; }
void ap_net_set_rcvbuf(int fd, int bytes) { (void)fd; (void)bytes; }
void ap_addr_set_port(struct ap_addr *addr, int port) { (void)addr; (void)port; }

/* ---- clock, timing, threads ---- */
static int ntp_dummy;
uint64_t ap_monotonic_ns(void) { return fz.clock_ns += 1000000; }
struct ap_ntp *ap_ntp_open(const char *bind_address, int *port) { (void)bind_address; if (port) *port = 7010; return (struct ap_ntp *)&ntp_dummy; }
void ap_ntp_start(struct ap_ntp *ntp, const struct ap_addr *peer, int peer_port) { (void)ntp; (void)peer; (void)peer_port; }
void ap_ntp_close(struct ap_ntp *ntp) { (void)ntp; }
/* As the real one: seconds since 1900 << 32, here from a clock that starts in December 2025. */
uint64_t ap_ntp_now(struct ap_ntp *ntp)
{
    (void)ntp;
    uint64_t ns = fz.clock_ns;
    return ((2208988800ull + 1766000000ull + ns / 1000000000ull) << 32) | (((ns % 1000000000ull) << 32) / 1000000000ull);
}
int ap_decoder_thread_create(pthread_t *thread, void *(*fn)(void *), void *arg) { return fz_pthread_create(thread, NULL, fn, arg); }
int ap_thread_prio(void) { return 10; }
uint64_t ap_thread_cpu_us(void) { return 0; }

/* ---- encryption: the bytes stay as they are; a tag ending in 0xA5 fails to open ---- */
int ap_chacha_open(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *aad, size_t aad_len,
                   const uint8_t *sealed, size_t len, uint8_t *out)
{
    (void)key; (void)nonce; (void)aad; (void)aad_len;
    if (len < AP_TAG_LEN || sealed[len - 1] == 0xA5)
        return -1;
    memmove(out, sealed, len - AP_TAG_LEN);
    return 0;
}
int ap_chacha_seal(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *aad, size_t aad_len,
                   const uint8_t *plain, size_t len, uint8_t *out)
{
    (void)key; (void)nonce; (void)aad; (void)aad_len;
    memmove(out, plain, len);
    memset(out + len, 0, AP_TAG_LEN);
    return 0;
}
void ap_cipher_init(struct ap_cipher *c, const uint8_t read_key[32], const uint8_t write_key[32]) { (void)read_key; (void)write_key; memset(c, 0, sizeof *c); }
int ap_cipher_encrypt(struct ap_cipher *c, const uint8_t *plain, size_t len, struct ap_buf *out) { (void)c; return ap_buf_append(out, plain, len); }
int ap_cipher_decrypt(struct ap_cipher *c, struct ap_buf *in, struct ap_buf *out)
{
    (void)c;
    if (ap_buf_append(out, in->data, in->len) != 0)
        return -1;
    in->len = 0;
    return 0;
}
int ap_hkdf(const uint8_t *ikm, size_t ikm_len, const char *salt, const char *info, uint8_t *out, size_t out_len)
{
    (void)ikm; (void)ikm_len; (void)salt; (void)info;
    memset(out, 0x42, out_len);
    return 0;
}
void ap_nonce64(uint8_t nonce[12], uint64_t counter)
{
    memset(nonce, 0, 4);
    for (int i = 0; i < 8; i++) nonce[4 + i] = (uint8_t)(counter >> (8 * i));
}

/* As in ap_crypto.c. */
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

/* ---- pairing (its TLV parsing is not part of this fuzzer) ---- */
void ap_pair_setup_handle(struct ap_session *s, const uint8_t *body, size_t len, struct ap_buf *out)
{
    (void)s; (void)body; (void)len;
    ap_buf_append(out, "\x06\x01\x02", 3);
}
void ap_pair_verify_handle(struct ap_session *s, const uint8_t *body, size_t len, struct ap_buf *out)
{
    (void)body; (void)len;
    s->pair_verify.started = true;
    s->pair_verify.verified = fz.verify_ok;
    memset(s->pair_verify.shared, 7, sizeof s->pair_verify.shared);
    ap_buf_append(out, "\x06\x01\x04", 3);
}
int ap_auth_setup_handle(struct cp_mfi *mfi, const uint8_t *body, size_t len, struct ap_buf *out)
{
    (void)mfi; (void)body;
    if (len == 0)
        return -1;
    return ap_buf_append(out, "auth", 4);
}
void ap_pair_setup_reset(struct ap_pair_setup *ps) { (void)ps; }
void ap_srp_ahead_prepare(struct airplay_server *server) { (void)server; }

/* ---- screen and iAP tunnel: their own fuzzers cover them ---- */
static int screen_dummy, iap_dummy;
struct ap_screen *ap_screen_open(struct ap_session *s, int type, const uint8_t key[32], int *port)
{
    (void)s; (void)type; (void)key;
    if (port) *port = 7300;
    return fz.screen_ok ? (struct ap_screen *)&screen_dummy : NULL;
}
void ap_screen_close(struct ap_screen *screen) { (void)screen; }
struct ap_iap *ap_iap_open(struct ap_session *s, const uint8_t key[32], int *port) { (void)s; (void)key; if (port) *port = 7400; return (struct ap_iap *)&iap_dummy; }
void ap_iap_close(struct ap_iap *iap) { (void)iap; }
struct cp_stream *ap_iap_stream(struct ap_iap *iap) { (void)iap; return NULL; }
