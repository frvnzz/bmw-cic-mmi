/* RFCOMM frames from the remote device. Input: flag byte, then u16-length-prefixed frames. */
#include <stdlib.h>
#include <string.h>
#include "bt_rfcomm.h"
static int tx(void *u, const uint8_t *p, size_t n) { (void)u; if (n) (void)((volatile const uint8_t *)p)[n - 1]; return 0; }
static void rd(void *u, struct cp_stream *s) { (void)u; (void)s; }
static void cl(void *u) { (void)u; }
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 1)
        return 0;
    struct bt_rfcomm_ops ops = {tx, rd, cl, NULL};
    struct bt_rfcomm *rf = bt_rfcomm_create(d[0] & 1, &ops);
    if (!rf)
        return 0;
    if (d[0] & 2)
        bt_rfcomm_connect(rf, 1 + (d[0] >> 4));
    size_t off = 1;
    while (off + 2 <= n) {
        size_t len = d[off] | (size_t)d[off + 1] << 8;
        off += 2;
        if (len > n - off)
            len = n - off;
        uint8_t *f = malloc(len ? len : 1);
        memcpy(f, d + off, len);
        bt_rfcomm_input(rf, f, len);
        free(f);
        off += len;
    }
    if (d[0] & 4)
        bt_rfcomm_link_down(rf);
    bt_rfcomm_destroy(rf);
    return 0;
}
