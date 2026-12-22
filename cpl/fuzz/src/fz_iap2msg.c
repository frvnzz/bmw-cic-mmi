/* iAP2 message bodies the phone sends: one selector byte, then the body. */
#include "iap2_messages.h"
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (n < 1)
        return 0;
    const uint8_t *b = d + 1;
    size_t len = n - 1;
    switch (d[0] % 3) {
    case 0: {
        struct iap2_carplay_availability a;
        iap2_parse_carplay_availability(b, len, &a);
        break;
    }
    case 1:
        iap2_parse_wireless_carplay_update(b, len);
        break;
    default: {
        char bt[18], usb[64];
        iap2_parse_device_transport_identifier(b, len, bt, sizeof bt, usb, sizeof usb);
        break;
    }
    }
    return 0;
}
