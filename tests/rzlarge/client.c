#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {576, 584, 585, 592, 593, 600, 601, 608, 609,
                                616, 617, 624, 625, 632, 633, 640, 641, 648};
    measure_sizes(ROOT u"\\会議資料記録用紙.txt", lengths, sizeof lengths / sizeof lengths[0]);
}
