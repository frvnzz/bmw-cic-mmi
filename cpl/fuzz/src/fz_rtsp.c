/* RTSP/HTTP request parser: the first thing any client on the CarPlay network reaches. */
#include <stdlib.h>
#include <string.h>
#include "ap_rtsp.h"
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    size_t off = 0;
    for (int i = 0; i < 8 && off < n; i++) {
        struct ap_rtsp_msg *m = calloc(1, sizeof *m);
        size_t used = ap_rtsp_parse(d + off, n - off, m);
        if (used) {
            static const char *names[] = {"content-length", "cseq", "content-type", "x-apple-hkp", "user-agent", ""};
            for (unsigned k = 0; k < sizeof names / sizeof names[0]; k++) {
                const char *v = ap_rtsp_header(m, names[k]);
                if (v)
                    (void)strlen(v);
            }
            const char *p = ap_rtsp_log_path(m);
            if (p)
                (void)strlen(p);
            if (m->body && m->body_len)
                (void)((volatile const uint8_t *)m->body)[m->body_len - 1];
        }
        free(m);
        if (!used || used > n - off)
            break;
        off += used;
    }
    return 0;
}
