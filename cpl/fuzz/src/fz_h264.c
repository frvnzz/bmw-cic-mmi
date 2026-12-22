/* H.264 helpers (dsp_h264.c): the avcC and frames from mirroring and from CarPlay's main screen.
 * Selector byte, then the data. Buffers follow the sizes the header documents. */
#include <stdlib.h>
#include <string.h>
#include "dsp_h264.h"
static void touch(const uint8_t *p, size_t n) { if (p && n) (void)((volatile const uint8_t *)p)[n - 1]; }
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 1)
        return 0;
    uint8_t sel = d[0];
    size_t len = n - 1;
    uint8_t *in = malloc(len ? len : 1);
    memcpy(in, d + 1, len);
    struct dsp_au au;
    switch (sel % 4) {
    case 0: {                           /* Annex B or length4 -> length4 */
        size_t cap = len + len / 3 + 8;
        uint8_t *out = malloc(cap);
        memset(&au, 0, sizeof au);
        if (dsp_au_to_length4(in, len, out, cap, &au) == 0) {
            touch(out, au.out_len);
            touch(au.sps, au.sps_len);
            touch(au.pps, au.pps_len);
        }
        free(out);
        break;
    }
    case 1: {                           /* length4 inspect, then the slow path */
        memset(&au, 0, sizeof au);
        if (dsp_au_inspect_length4(in, len, &au) == 0) {
            touch(au.sps, au.sps_len);
            touch(au.pps, au.pps_len);
            if (!au.passthrough) {
                size_t cap = au.out_len;
                uint8_t *out = malloc(cap ? cap : 1);
                struct dsp_au au2;
                memset(&au2, 0, sizeof au2);
                if (dsp_au_filter_length4(in, len, out, cap, &au2) == 0)
                    touch(out, au2.out_len);
                free(out);
            }
        }
        break;
    }
    case 2: {                           /* avcC -> SPS, PPS, rebuilt avcC */
        const uint8_t *sps, *pps;
        size_t ns, np;
        unsigned cs = 0, cp = 0;
        if (dsp_avcc_parse(in, len, &sps, &ns, &pps, &np, &cs, &cp) == 0) {
            touch(sps, ns);
            touch(pps, np);
            struct dsp_sps s;
            dsp_sps_parse(sps, ns, &s);
            dsp_pps_cabac(pps, np);
            size_t cap = (sel & 0x80) ? 11 + ns + np : (size_t)(sel & 0x7f);
            uint8_t *out = malloc(cap ? cap : 1);
            size_t r = dsp_avcc_build(sps, ns, pps, np, out, cap);
            touch(out, r);
            free(out);
        }
        break;
    }
    default: {                          /* a bare SPS or PPS */
        struct dsp_sps s;
        dsp_sps_parse(in, len, &s);
        dsp_pps_cabac(in, len);
        break;
    }
    }
    free(in);
    return 0;
}
