#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {568, 576, 577, 584, 585, 592, 593, 600, 601,
                                608, 609, 616, 617, 624, 625, 632, 633, 640};
    measure_sizes(ROOT u"\\LONGFILENAME.TXT", lengths, sizeof lengths / sizeof lengths[0]);
}
