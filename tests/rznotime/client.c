#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {592, 600, 601, 608, 609, 616, 617, 624, 625,
                                632, 633, 640, 641, 648, 649, 656, 657, 664};
    measure_sizes(ROOT u"\\a.b.c.d", lengths, sizeof lengths / sizeof lengths[0]);
}
