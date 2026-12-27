#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {128, 192, 256, 400, 512, 576, 600, 620, 640,
                                656, 672, 688, 704, 720, 736, 752, 768, 784};
    measure_sizes(B, lengths, sizeof lengths / sizeof lengths[0]);
}
