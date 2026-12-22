/* iAP2 link layer: the first bytes the phone sends over USB or Bluetooth, before authentication.
 * Input: flag byte, then chunks (u8 length, u8 milliseconds to advance, bytes). */
#include <stdlib.h>
#include <string.h>
#include "iap2_link.h"
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 1)
        return 0;
    struct iap2_link_config cfg = {
        .max_outgoing = 4, .max_outgoing_delta = 2, .ack_timeout_ms = 100, .zero_ack = d[0] & 2 ? 1 : 0,
        .control_session_version = 2, .max_queued_packets = 16, .max_out_of_order_packets = 4,
        .max_pending_output_bytes = 1 << 16, .max_pending_events = 32,
    };
    struct iap2_link_engine *e = iap2_link_engine_new(&cfg);
    if (!e)
        return 0;
    int64_t now = 1000;
    iap2_link_start(e, d[0] & 1, now);
    size_t off = 1;
    while (off + 2 <= n) {
        size_t len = d[off];
        now += d[off + 1];
        off += 2;
        if (len > n - off)
            len = n - off;
        uint8_t *chunk = malloc(len ? len : 1);
        memcpy(chunk, d + off, len);
        iap2_link_feed(e, chunk, len, now);
        free(chunk);
        off += len;
        iap2_link_advance_time(e, now);
        struct iap2_link_event ev;
        while (iap2_link_poll_event(e, &ev))
            free(ev.bytes);
        size_t olen;
        const uint8_t *o = iap2_link_take_output(e, &olen);
        if (o && olen)
            (void)((volatile const uint8_t *)o)[olen - 1];
        if ((d[0] & 4) && iap2_link_writable(e)) {
            static const uint8_t msg[] = {0x40, 0x40, 0x00, 0x06, 0x1d, 0x00};
            iap2_link_send(e, 10, msg, sizeof msg, now);
        }
    }
    if (d[0] & 8)
        iap2_link_feed_eof(e);
    struct iap2_link_event ev;
    while (iap2_link_poll_event(e, &ev))
        free(ev.bytes);
    iap2_link_engine_free(e);
    return 0;
}
