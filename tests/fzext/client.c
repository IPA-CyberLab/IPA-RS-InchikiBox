#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {580, 592, 600, 608, 616, 624, 625, 632,
                                633, 640, 641, 648, 649, 656, 657, 664};
    measure_sizes(ROOT u"\\comptes.txt", lengths, sizeof lengths / sizeof lengths[0]);
}
