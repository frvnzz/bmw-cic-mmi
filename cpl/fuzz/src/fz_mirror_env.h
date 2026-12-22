#ifndef FZ_MIRROR_ENV_H
#define FZ_MIRROR_ENV_H
#include <stddef.h>
#include <stdint.h>
#define FZ_CONN_FD 10
#define FZ_LISTEN_FD 20
#define FZ_STREAM_FD 30
struct fz_env {
    const uint8_t *conn, *stream;
    size_t conn_len, conn_pos, stream_len, stream_pos, chunk;
    int verify_ok, accept_stream, accepted, wanted;
};
extern struct fz_env fz;
#endif
