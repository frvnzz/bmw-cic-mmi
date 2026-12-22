/* The main CarPlay session: the control connection (RTSP over the paired channel), the UDP audio streams
 * (100..102) and the buffered audio stream (103). Sockets, clock, encryption and pairing are stand-ins
 * (stub_session_env.c); the parsing and state code is the real one, threads run in the fuzzer's.
 *
 * Byte 0: bits 0-1 mode (0, 3: control connection; 1: UDP audio stream; 2: buffered audio stream),
 *         bit 2 pair-verify succeeds, bit 3 mainBuffered offered, bit 4 audio wanted, bit 5 screen opens,
 *         bits 6-7 control read size (0: everything at once, else n * 97 bytes).
 * Control: the rest is what the phone sends.
 * UDP audio: byte 1 bits 0-1 stream type (100, 101, 102), bit 2 Opus offered, bit 3 AAC on 102 offered,
 *         bits 4-6 audioType; byte 2 audioFormat (one of the formats below); bytes 3-4 audioLatencyMs and
 *         bytes 5-6 controlPort (little endian); then packets: u16 LE length (top bit: to the control port).
 * Buffered audio: byte 1 audioFormat, bytes 2-3 audioLatencyMs, byte 4 number of control requests (0..3),
 *         each a method byte and a u16 LE length with a bplist; then the TCP stream. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fz_session_env.h"
#include "ap_internal.h"
#include "ap_bplist.h"
#include "cp_log.h"

static void touch(const void *p, size_t n) { if (p && n) (void)((volatile const uint8_t *)p)[n - 1]; }
static void touch_str(const char *s) { if (s) touch(s, strlen(s) + 1); }

static void cb_video_config(void *u, int t, enum airplay_video_codec c, const uint8_t *r, size_t n) { (void)u; (void)t; (void)c; touch(r, n); }
static void cb_video_frame(void *u, int t, const uint8_t *d, size_t n, uint64_t ts) { (void)u; (void)t; (void)ts; touch(d, n); }
static int cb_video_wanted(void *u, int t) { (void)u; (void)t; return 1; }
static void cb_audio_open(void *u, int t, const struct airplay_audio_format *f) { (void)u; (void)t; touch_str(f->audio_type); }
static void cb_audio_packet(void *u, int t, const uint8_t *d, size_t n, uint32_t ts, uint16_t seq) { (void)u; (void)t; (void)ts; (void)seq; touch(d, n); }
static void cb_audio_lost(void *u, int t, unsigned c) { (void)u; (void)t; (void)c; }
static int cb_audio_wanted(void *u, int t) { (void)u; (void)t; return fz.audio_wanted; }
static void cb_audio_close(void *u, int t) { (void)u; (void)t; }
static void cb_audio_flush(void *u, int t) { (void)u; (void)t; }
static void cb_mic_open(void *u, const struct airplay_audio_format *f) { (void)u; (void)f; }
static void cb_mic_close(void *u) { (void)u; }
static void cb_session_state(void *u, enum airplay_state st) { (void)u; (void)st; }
static void cb_command(void *u, const char *type, const char *params) { (void)u; touch_str(type); touch_str(params); }
static void cb_phone_call(void *u, bool on) { (void)u; (void)on; }
static void cb_teardown_all(void *u) { (void)u; }
static void cb_phone_ids(void *u, const char *bt, const char *wifi) { (void)u; touch_str(bt); touch_str(wifi); }

static struct airplay_server *make_server(uint8_t flags, uint8_t audio_flags)
{
    struct airplay_server *sv = calloc(1, sizeof *sv);
    struct airplay_config *c = &sv->cfg;
    c->name = "BMW";
    c->device_id = "AA:BB:CC:DD:EE:FF";
    c->bluetooth_address = "AA:BB:CC:DD:EE:F0";
    c->model = "CarPlay";
    c->manufacturer = "CarPlay";
    c->source_version = "950.7.1";
    c->width_px = 1280; c->height_px = 480; c->width_mm = 223; c->height_mm = 84; c->max_fps = 30;
    c->view_areas[0] = (struct airplay_view_area){0};
    c->view_area_count = 0;
    c->hevc = (flags >> 5) & 1;
    c->microphone = true;
    c->entertainment_sample_rate = 48000;
    c->voice_opus = (audio_flags >> 2) & 1;
    c->main_high_aac = (audio_flags >> 3) & 1;
    c->main_buffered = (flags >> 3) & 1;
    c->oem_icon_label = "BMW";
    c->screen_idle_timeout_ms = 0;
    sv->cb = (struct airplay_callbacks){
        .video_config = cb_video_config, .video_frame = cb_video_frame, .video_wanted = cb_video_wanted,
        .audio_open = cb_audio_open, .audio_packet = cb_audio_packet, .audio_lost = cb_audio_lost,
        .audio_wanted = cb_audio_wanted, .audio_close = cb_audio_close, .audio_flush = cb_audio_flush,
        .mic_open = cb_mic_open, .mic_close = cb_mic_close, .session_state = cb_session_state,
        .command = cb_command, .phone_call = cb_phone_call, .teardown_all = cb_teardown_all,
        .phone_ids = cb_phone_ids};
    memset(sv->seed, 1, 32);
    memset(sv->public_key, 2, 32);
    memset(sv->public_key_hex, 'a', 64);
    strcpy(sv->pairing_id, "2e388006-13ba-4041-9a67-25dd4a43d536");
    strcpy(sv->device_id, "AA:BB:CC:DD:EE:FF");
    strcpy(sv->bt_address, "AA:BB:CC:DD:EE:F0");
    sv->listen_fd = -1;
    atomic_store(&sv->night_mode, -1);
    pthread_mutex_init(&sv->lock, NULL);
    pthread_mutex_init(&sv->pair_lock, NULL);
    pthread_mutex_init(&sv->back_lock, NULL);
    return sv;
}

static struct ap_session *make_session(struct airplay_server *sv)
{
    struct ap_session *s = calloc(1, sizeof *s);
    s->server = sv;
    s->id = 1;
    s->fd = FZ_CTL_FD;
    s->ev_listen_fd = s->ev_fd = s->keepalive_fd = -1;
    memset(s->pair_verify.shared, 7, 32);
    pthread_mutex_init(&s->ev_lock, NULL);
    return s;
}

static const uint64_t kFormats[] = {4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 16384, 32768,
                                    0x400000, 0x800000, 0x10000000, 0x20000000, 0x40000000, 0};
static const char *const kAudioTypes[] = {"default", "media", "telephony", "speechRecognition",
                                          "compatibility", "alert", "Media", NULL};

static uint64_t format_of(uint8_t b) { return kFormats[b % (sizeof kFormats / sizeof kFormats[0])]; }

static void run_audio(struct ap_session *s, uint8_t af, const uint8_t *d, size_t n)
{
    if (n < 6)
        return;
    static const int types[] = {100, 101, 102, 102};
    struct ap_pl *req = ap_pl_dict();
    ap_pl_set(req, "streamConnectionID", ap_pl_uint(0x1122334455667788ull));
    ap_pl_set(req, "audioFormat", ap_pl_uint(format_of(d[0])));
    ap_pl_set(req, "audioLatencyMs", ap_pl_uint((uint64_t)(d[1] | d[2] << 8)));
    ap_pl_set(req, "controlPort", ap_pl_uint((uint64_t)(d[3] | d[4] << 8)));
    const char *at = kAudioTypes[(af >> 4) & 7];
    if (at)
        ap_pl_set(req, "audioType", ap_pl_str(at));
    struct ap_pl *reply = NULL;
    struct ap_audio *a = ap_audio_open(s, types[af & 3], req, &reply);
    ap_pl_free(req);
    ap_pl_free(reply);
    if (!a)
        return;
    fz.pkt = d + 5;
    fz.pkt_len = n - 5;
    fz_audio_run(a);
    ap_pl_free(ap_audio_feedback(a, ap_ntp_now(NULL)));
    ap_audio_close(a);
}

static void run_buffered(struct ap_session *s, const uint8_t *d, size_t n)
{
    static const char *const methods[] = {"SETRATEANCHORTIME", "SETRATE", "FLUSHBUFFERED", "GETANCHOR"};
    if (n < 4)
        return;
    uint8_t shk[32];
    memset(shk, 9, sizeof shk);
    struct ap_pl *req = ap_pl_dict();
    ap_pl_set(req, "shk", ap_pl_data(shk, sizeof shk));
    ap_pl_set(req, "audioFormat", ap_pl_uint(format_of(d[0])));
    ap_pl_set(req, "audioLatencyMs", ap_pl_uint((uint64_t)(d[1] | d[2] << 8)));
    ap_pl_set(req, "streamConnectionID", ap_pl_uint(42));
    struct ap_pl *reply = NULL;
    struct ap_buffered *b = ap_buffered_open(s, req, &reply);
    ap_pl_free(req);
    ap_pl_free(reply);
    if (!b)
        return;
    size_t off = 4;
    for (unsigned i = 0; i < (d[3] & 3u) && off + 3 <= n; i++) {
        const char *method = methods[d[off] & 3];
        size_t pl = d[off + 1] | (size_t)d[off + 2] << 8;
        off += 3;
        if (pl > n - off) pl = n - off;
        struct ap_pl *body = ap_bplist_decode(d + off, pl);
        off += pl;
        if (!body)
            body = ap_pl_dict();
        ap_pl_free(ap_buffered_control(b, method, body));
        ap_pl_free(body);
    }
    fz.tcp = d + off;
    fz.tcp_len = n - off;
    fz_buffered_run(b);
    ap_pl_free(ap_buffered_feedback(b, ap_ntp_now(NULL)));
    ap_buffered_close(b);
}

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 1)
        return 0;
    memset(&fz, 0, sizeof fz);
    fz.data_fd = fz.control_fd = -1;
    fz.clock_ns = 1000000000ull;
    fz.verify_ok = (d[0] >> 2) & 1;
    fz.audio_wanted = (d[0] >> 4) & 1;
    fz.screen_ok = (d[0] >> 5) & 1;
    fz.chunk = (size_t)(d[0] >> 6) * 97;
    int control = (d[0] & 3) == 0 || (d[0] & 3) == 3;
    uint8_t af = control ? 0x0c : n > 1 ? d[1] : 0;   /* the control connection offers AAC on 102 and Opus */
    struct airplay_server *sv = make_server(d[0], af);
    struct ap_session *s = make_session(sv);
    s->pair_verify.started = s->pair_verify.verified = !control;   /* the stream modes start as after pair-verify */
    switch (d[0] & 3) {
    case 1:
        if (n > 2)
            run_audio(s, af, d + 2, n - 2);
        break;
    case 2:
        run_buffered(s, d + 1, n - 1);
        break;
    default:
        fz.ctl = d + 1;
        fz.ctl_len = n - 1;
        fz_control_run(s);
        break;
    }
    pthread_mutex_destroy(&s->ev_lock);
    free(s);
    pthread_mutex_destroy(&sv->lock);
    pthread_mutex_destroy(&sv->pair_lock);
    pthread_mutex_destroy(&sv->back_lock);
    free(sv);
    return 0;
}

/* Every log line is still formatted (debug level), but goes nowhere. */
static void quiet_sink(const char *line) { (void)line; }
static void stderr_sink(const char *line) { fprintf(stderr, "%s\n", line); }
int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    cp_log_threshold = CP_LOG_DEBUG;
    cp_log_sink = getenv("FZ_LOG") ? stderr_sink : quiet_sink;   /* FZ_LOG=1: show the log of a single run */
    return 0;
}
