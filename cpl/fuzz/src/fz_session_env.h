/* Shared state of the CarPlay session fuzzer (fz_session.c and its stubs). */
#ifndef FZ_SESSION_ENV_H
#define FZ_SESSION_ENV_H
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#define FZ_CTL_FD 10     /* the control connection */
#define FZ_LISTEN_FD 20  /* every TCP listener */
#define FZ_BUF_FD 30     /* the buffered audio connection */
#define FZ_UDP_FD 40     /* UDP sockets count up from here */

struct fz_sess {
    const uint8_t *ctl; size_t ctl_len, ctl_pos, chunk;    /* control connection bytes */
    const uint8_t *pkt; size_t pkt_len, pkt_pos;           /* UDP packets: u16 LE length, top bit: control port */
    int data_fd, control_fd;                               /* the audio stream's ports */
    const uint8_t *tcp; size_t tcp_len, tcp_pos;           /* buffered audio connection bytes */
    int accepted;
    int next_udp;
    int verify_ok, audio_wanted, screen_ok;
    uint64_t clock_ns;
};
extern struct fz_sess fz;

/* Threads are not started: the fuzzer calls the thread functions itself. */
int fz_pthread_create(pthread_t *t, const pthread_attr_t *attr, void *(*fn)(void *), void *arg);
int fz_pthread_join(pthread_t t, void **ret);

struct ap_session;
struct ap_audio;
struct ap_buffered;
void fz_control_run(struct ap_session *s);  /* fz_session_ctl.c: the control thread */
void fz_audio_run(struct ap_audio *a);      /* fz_session_audio.c: the audio stream's data thread */
void fz_buffered_run(struct ap_buffered *b); /* fz_session_buf.c: the buffered stream's receive thread */
#endif
