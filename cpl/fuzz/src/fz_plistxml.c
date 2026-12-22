/* XML plist parser: lockdown and usbmux replies from the wired iPhone. */
#include <stdlib.h>
#include "plist_xml.h"
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    struct pl *p = pl_from_xml((const char *)d, n);
    if (!p)
        return 0;
    size_t len = 0;
    char *xml = pl_to_xml(p, &len);
    if (xml) {
        struct pl *again = pl_from_xml(xml, len);
        pl_free(again);
        free(xml);
    }
    struct pl *c = pl_copy(p);
    pl_free(c);
    pl_free(p);
    return 0;
}
