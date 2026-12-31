// The documented family argument is 32 bits. Check narrowing and
// unsupported address families without reporting any endpoint or count.
#include "../pathslots/output.h"
#include "../udpfields/stats.h"
static union {
    Stats small;
    Stats2 large;
    unsigned char raw[40];
} output;
static const D families[] = {0, 1, 7, 65535, 0x10002, 0x10017, 0xffffffffu, 23};
void start(void) {
    for (D pass = 0; pass < 2; pass++) {
        unsigned char fill = pass ? 0xb3 : 0x4d;
        for (D mode = 0; mode < 2; mode++) {
            for (D k = 0; k < sizeof(families) / sizeof(*families); k++) {
                for (D i = 0; i < sizeof(output.raw); i++)
                    output.raw[i] = fill;
                D af = families[k];
                D status = mode ? GetUdpStatisticsEx2(&output.large, af)
                                : GetUdpStatisticsEx(&output.small, af);
                D changed = 0;
                for (D i = 0; i < sizeof(output.raw); i++) {
                    if (i < (mode ? sizeof(Stats2) : sizeof(Stats)))
                        changed |= output.raw[i] != fill;
                    else
                        CHECK(output.raw[i] == fill, 3);
                }
                if (pos)
                    append("/");
                number(status);
                append(",");
                number(changed);
            }
        }
    }
    finish(0);
}
