#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {696, 704, 712, 713, 720, 721, 728, 729, 736,
                                737, 744, 745, 752, 753, 760, 776, 792};
    measure_sizes(ROOT u"\\12345678", lengths, sizeof lengths / sizeof lengths[0]);
}
