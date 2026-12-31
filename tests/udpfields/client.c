// Observe only return codes and the extent of writes in our own buffer.
// Do not read a host endpoint table, send packets, or log counter values.
#include "../pathslots/output.h"
#include "stats.h"
static struct {
    Q front;
    union {
        Stats short_form;
        Stats2 long_form;
        unsigned char bytes[40];
    } value;
    Q back;
} box;
static void probe(D variant, D af, unsigned char fill) {
    for (D i = 0; i < 40; ++i)
        box.value.bytes[i] = fill;
    box.front = box.back = 0x47e037d;
    D code = !variant       ? GetUdpStatistics(&box.value.short_form)
             : variant == 1 ? GetUdpStatisticsEx(&box.value.short_form, af)
                            : GetUdpStatisticsEx2(&box.value.long_form, af);
    CHECK(box.front == box.back && box.front == 0x47e037d, 1);
    D limit = variant == 2 ? 28 : 20, kept = 0, zero = 0, untouched = 1;
    for (D i = 0; i < 40; ++i) {
        unsigned char b = box.value.bytes[i];
        if (i < limit)
            untouched &= b == fill;
        else if (i < limit + 4) {
            kept += b == fill;
            zero += b == 0;
        } else
            CHECK(b == fill, 2);
    }
    if (pos)
        append("/");
    number(code);
    append(",");
    number(untouched);
    append(",");
    number(kept);
    append(",");
    number(zero);
}
void start(void) {
    for (D i = 0; i < 2; ++i) {
        unsigned char fill = i ? 0x53 : 0xa5;
        probe(0, 2, fill);
        for (D variant = 1; variant <= 2; ++variant) {
            probe(variant, 2, fill);
            probe(variant, 23, fill);
            probe(variant, 7, fill);
        }
    }
    finish(0);
}
