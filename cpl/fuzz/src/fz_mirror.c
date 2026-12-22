/* Screen mirroring receiver (ap_mirror.c, included so its internal functions can be called).
 * Byte 0: bits 0-1 mode (0, 3: RTSP connection; 1: video stream; 2: sound packets), bit 2 pair-verify signature
 * accepted, bit 3 frames wanted, bits 4-7 read size (0: whole chunks, else n * 61 bytes). The rest is the data. */
#include "fz_mirror_env.h"
#include "ap_mirror.c"
#include "dsp_h264.h"

static void touch(const uint8_t *p, size_t n) { if (p && n) (void)((volatile const uint8_t *)p)[n - 1]; }
static void cb_session(void *u, int on) { (void)u; (void)on; }
static void cb_stream(void *u, int on) { (void)u; (void)on; }
static void cb_video_config(void *u, const uint8_t *avcc, size_t len)
{
    static uint8_t cfg[1024];                    /* cicplay's session.mirror_cfg */
    (void)u;
    if (len > sizeof cfg)
        return;
    memcpy(cfg, avcc, len);
    const uint8_t *sps, *pps; size_t ns, np; unsigned cs, cp;
    if (dsp_avcc_parse(cfg, len, &sps, &ns, &pps, &np, &cs, &cp) == 0) {
        struct dsp_sps s;
        dsp_sps_parse(sps, ns, &s);
        dsp_pps_cabac(pps, np);
    }
}
static void cb_video_frame(void *u, const uint8_t *data, size_t len)
{
    struct dsp_au au;
    (void)u;
    memset(&au, 0, sizeof au);
    if (dsp_au_inspect_length4(data, len, &au) == 0 && !au.passthrough) {
        uint8_t *out = malloc(au.out_len ? au.out_len : 1);
        struct dsp_au au2;
        memset(&au2, 0, sizeof au2);
        if (dsp_au_filter_length4(data, len, out, au.out_len, &au2) == 0)
            touch(out, au2.out_len);
        free(out);
    }
}
static int cb_video_wanted(void *u) { (void)u; return fz.wanted; }
static void cb_audio_open(void *u, int ct, int rate, int ch, int spf) { (void)u; (void)ct; (void)rate; (void)ch; (void)spf; }
static void cb_audio_packet(void *u, const uint8_t *au, size_t len, unsigned lost) { (void)u; (void)lost; touch(au, len); }
static void cb_audio_close(void *u) { (void)u; }

static struct ap_mirror *make_receiver(void)
{
    struct ap_mirror *m = calloc(1, sizeof *m);
    m->cfg.name = "CIC";
    m->cfg.width_px = 800;
    m->cfg.height_px = 480;
    m->cfg.max_fps = 30;
    m->cb = (struct ap_mirror_callbacks){cb_session, cb_stream, cb_video_config, cb_video_frame, cb_video_wanted,
                                         cb_audio_open, cb_audio_packet, cb_audio_close};
    memset(m->seed, 1, 32);
    memset(m->public_key, 2, 32);
    ap_hex(m->public_hex, m->public_key, 32);
    strcpy(m->device_id, "AA:BB:CC:DD:EE:FF");
    strcpy(m->hw_hex, "aabbccddeeff");
    strcpy(m->pi, "2e388006-13ba-4041-9a67-25dd4a43d536");
    strcpy(m->raop_name, "AABBCCDDEEFF@CIC");
    m->listen_fd = -1;
    pthread_mutex_init(&m->lock, NULL);
    return m;
}

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 1)
        return 0;
    memset(&fz, 0, sizeof fz);
    fz.verify_ok = (d[0] >> 2) & 1;
    fz.wanted = (d[0] >> 3) & 1;
    fz.chunk = (size_t)(d[0] >> 4) * 61;
    struct ap_mirror *m = make_receiver();
    const uint8_t *data = d + 1;
    size_t len = n - 1;
    switch (d[0] & 3) {
    case 1: {
        static const uint8_t key[16] = {1}, iv[16] = {2};
        struct mirror_stream *st = calloc(1, sizeof *st);
        st->m = m;
        st->fd = -1;
        st->listen_fd = FZ_LISTEN_FD;
        ap_mirror_ctr_init(&st->ctr, key, iv);
        fz.stream = data;
        fz.stream_len = len;
        fz.accept_stream = 1;
        stream_main(st);
        ap_mirror_ctr_free(&st->ctr);
        free(st);
        break;
    }
    case 2: {
        struct mirror_audio a;
        memset(&a, 0, sizeof a);
        a.m = m;
        a.deliver = 1;
        memset(a.key, 3, 16);
        memset(a.iv, 4, 16);
        size_t off = 0;
        while (off + 2 <= len) {
            size_t pl = data[off] | (size_t)data[off + 1] << 8;
            off += 2;
            if (pl > len - off) pl = len - off;
            if (pl > 2048) pl = 2048;            /* audio_main's buffer */
            uint8_t *pkt = malloc(pl ? pl : 1);
            memcpy(pkt, data + off, pl);
            audio_data(&a, pkt, pl);
            free(pkt);
            off += pl;
        }
        break;
    }
    default: {
        struct mirror_conn *c = calloc(1, sizeof *c);
        c->m = m;
        c->id = 1;
        c->fd = FZ_CONN_FD;
        memcpy(c->verify.seed, m->seed, 32);
        fz.conn = data;
        fz.conn_len = len;
        conn_main(c);
        free(c);
        break;
    }
    }
    if (m->stream)
        stream_close(m->stream);
    pthread_mutex_destroy(&m->lock);
    free(m);
    return 0;
}

/* Every log line is still formatted (debug level), but goes nowhere. */
static void quiet_sink(const char *line) { (void)line; }
int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    cp_log_threshold = CP_LOG_DEBUG;
    cp_log_sink = quiet_sink;
    return 0;
}
