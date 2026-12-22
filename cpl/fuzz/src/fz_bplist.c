/* bplist decoder: what every RTSP request body from the phone goes through. */
#include <stdlib.h>
#include "ap_bplist.h"
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    struct ap_pl *pl = ap_bplist_decode(d, n);
    if (!pl)
        return 0;
    free(ap_pl_dump(pl));
    uint8_t *out = NULL;
    size_t out_len = 0;
    if (ap_bplist_encode(pl, &out, &out_len) == 0) {
        struct ap_pl *again = ap_bplist_decode(out, out_len);
        ap_pl_free(again);
    }
    free(out);
    ap_pl_free(pl);
    return 0;
}
