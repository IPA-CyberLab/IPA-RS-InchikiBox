#include "../fyshort/api.h"
void start(void) {
    static const U lengths[] = {768, 780, 792,  800,  808,  816,  832,  864,  896,
                                930, 960, 1000, 1024, 1536, 2048, 4095, 4096, 4097};
    measure_sizes(A, lengths, sizeof lengths / sizeof lengths[0]);
}
