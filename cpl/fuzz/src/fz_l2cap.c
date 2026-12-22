/* L2CAP signalling and data from the remote Bluetooth device. Input: flag byte, then u16-length-prefixed PDUs. */
#include <stdlib.h>
#include <string.h>
#include "bt_l2cap.h"
static int tx(void *u, const uint8_t *p, size_t n) { (void)u; if (n) (void)((volatile const uint8_t *)p)[n - 1]; return 0; }
static void op(void *u, uint16_t c, uint16_t p, int i) { (void)u; (void)c; (void)p; (void)i; }
static void da(void *u, uint16_t c, uint16_t p, const uint8_t *d, size_t n) { (void)u; (void)c; (void)p; if (n) (void)((volatile const uint8_t *)d)[n - 1]; }
static void cl(void *u, uint16_t c, uint16_t p) { (void)u; (void)c; (void)p; }
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 1)
        return 0;
    struct bt_l2cap_ops ops = {tx, op, da, cl, NULL};
    struct bt_l2cap *l2 = bt_l2cap_create(&ops);
    if (!l2)
        return 0;
    uint16_t cid = 0;
    if (d[0] & 1)
        cid = bt_l2cap_connect(l2, (d[0] & 2) ? 0x0003 : 0x0001);
    size_t off = 1;
    while (off + 2 <= n) {
        size_t len = d[off] | (size_t)d[off + 1] << 8;
        off += 2;
        if (len > n - off)
            len = n - off;
        uint8_t *pdu = malloc(len ? len : 1);
        memcpy(pdu, d + off, len);
        bt_l2cap_input(l2, pdu, len);
        free(pdu);
        off += len;
    }
    if (cid && (d[0] & 4)) {
        static const uint8_t msg[] = "hello";
        bt_l2cap_send(l2, cid, msg, sizeof msg);
    }
    bt_l2cap_destroy(l2);
    return 0;
}
