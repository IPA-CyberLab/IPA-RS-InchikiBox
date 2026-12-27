#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {712, 720, 728, 729, 736, 737, 744, 745, 752,
                                753, 760, 761, 768, 769, 776, 792, 808};
    measure_sizes(ROOT u"\\AbC", lengths, sizeof lengths / sizeof lengths[0]);
}
