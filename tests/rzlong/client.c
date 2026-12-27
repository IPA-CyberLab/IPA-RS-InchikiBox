#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {584, 592, 593, 600, 601, 608, 609, 616, 617,
                                624, 625, 632, 633, 640, 641, 648, 649, 656};
    measure_sizes(ROOT u"\\資料記録.xlsx", lengths, sizeof lengths / sizeof lengths[0]);
}
