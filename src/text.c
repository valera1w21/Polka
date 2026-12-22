#include "text.h"

static BOOL is_bidi_control(wchar_t c)
{
    return (c >= 0x202A && c <= 0x202E) ||   /* LRE, RLE, PDF, LRO, RLO */
           (c >= 0x2066 && c <= 0x2069) ||   /* LRI, RLI, FSI, PDI */
           c == 0x200E || c == 0x200F ||     /* LRM, RLM */
           c == 0x061C;                      /* ALM */
}

void text_strip_bidi(wchar_t *s)
{
    wchar_t *out = s;
    for (const wchar_t *in = s; *in; in++)
        if (!is_bidi_control(*in))
            *out++ = *in;
    *out = 0;
}
