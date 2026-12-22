/* ap_buf_append as in ap_crypto.c, without the rest of that file (it needs mbedTLS). */
#include <stdlib.h>
#include <string.h>
#include "ap_crypto.h"
int ap_buf_append(struct ap_buf *b, const void *data, size_t len)
{
    if (b->len + len > b->cap) {
        size_t cap = b->cap ? b->cap : 256;
        while (cap < b->len + len)
            cap *= 2;
        uint8_t *grown = realloc(b->data, cap);
        if (!grown)
            return -1;
        b->data = grown;
        b->cap = cap;
    }
    if (len)
        memcpy(b->data + b->len, data, len);
    b->len += len;
    return 0;
}
