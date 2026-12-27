#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {1,  2,  7,  8,  9,   15,  16,  17,  24,
                                25, 26, 64, 99, 120, 128, 129, 256, 257};
    measure_sizes(A, lengths, sizeof lengths / sizeof lengths[0]);
}
