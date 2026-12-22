/* SDP: requests from any Bluetooth device in range, and the phone's replies. */
#include <stdlib.h>
#include <string.h>
#include "bt_sdp.h"
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 1)
        return 0;
    if (d[0] & 1) {
        uint8_t *in = malloc(n - 1 ? n - 1 : 1), out[1024];
        memcpy(in, d + 1, n - 1);
        size_t r = bt_sdp_server_handle(in, n - 1, out, (d[0] & 2) ? 48 : sizeof out);
        (void)r;
        free(in);
    } else {
        uint8_t *in = malloc(n - 1 ? n - 1 : 1);
        memcpy(in, d + 1, n - 1);
        bt_sdp_client_parse_rfcomm_ch(in, n - 1);
        free(in);
    }
    return 0;
}
