#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {1,   16,  64,  256, 384, 500, 512, 560, 592,
                                624, 656, 688, 720, 752, 784, 816, 848, 880};
    measure_sizes(ROOT u"\\会議資料記録用紙.txt", lengths, sizeof lengths / sizeof lengths[0]);
}
