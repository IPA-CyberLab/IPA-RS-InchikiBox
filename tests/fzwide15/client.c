#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {600, 608, 609, 616, 617, 624, 625, 632, 633, 640, 648};
    measure_sizes(ROOT u"\\春春春春春春春春春春春春春春春", lengths,
                  sizeof lengths / sizeof lengths[0]);
}
