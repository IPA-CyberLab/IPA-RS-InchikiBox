#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {624, 632, 633, 640, 641, 648, 649, 656, 657, 664, 672};
    measure_sizes(ROOT u"\\春春春", lengths, sizeof lengths / sizeof lengths[0]);
}
