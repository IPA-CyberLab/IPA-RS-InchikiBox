#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {688, 696, 704, 705, 712, 713, 720, 721, 728,
                                729, 736, 737, 744, 745, 752, 768, 784};
    measure_sizes(ROOT u"\\AB12f678.XyZ", lengths, sizeof lengths / sizeof lengths[0]);
}
