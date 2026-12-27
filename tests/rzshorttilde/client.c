#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {704, 712, 720, 721, 728, 729, 736, 737, 744,
                                745, 752, 753, 760, 761, 768, 784, 800};
    measure_sizes(ROOT u"\\X~1.TXT", lengths, sizeof lengths / sizeof lengths[0]);
}
