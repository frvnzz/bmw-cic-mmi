/* FairPlay v3 as screen mirroring runs it: fp-setup message 1, message 2, then the SETUP ekey.
 * Input: three length bytes, then the three messages back to back. */
#include <stdlib.h>
#include <string.h>
#include "ap_fairplay.h"
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 3)
        return 0;
    size_t l1 = d[0], l2 = d[1] + (d[1] >= 128 ? 36 : 0), l3 = d[2];
    const uint8_t *p = d + 3, *end = d + n;
    struct ap_fairplay *fp = calloc(1, sizeof *fp);
    uint8_t r1[AP_FP_REPLY1_LEN], r2[AP_FP_REPLY2_LEN], key[16];
    uint8_t *m;
    if ((size_t)(end - p) < l1) l1 = (size_t)(end - p);
    m = malloc(l1 ? l1 : 1); memcpy(m, p, l1); p += l1;
    ap_fairplay_setup(fp, m, l1, r1); free(m);
    if ((size_t)(end - p) < l2) l2 = (size_t)(end - p);
    m = malloc(l2 ? l2 : 1); memcpy(m, p, l2); p += l2;
    ap_fairplay_handshake(fp, m, l2, r2); free(m);
    if ((size_t)(end - p) < l3) l3 = (size_t)(end - p);
    m = malloc(l3 ? l3 : 1); memcpy(m, p, l3);
    ap_fairplay_decrypt(fp, m, l3, key); free(m);
    free(fp);
    return 0;
}
