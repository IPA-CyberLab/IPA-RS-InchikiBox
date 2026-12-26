#include "../localeid/api.h"
void start(void) {
    U types[] = {0xc, 0xe, 0xf, 0x10, 0x14, 0x15, 0x1d, 0x1e, 0x1f, 0x20, 0x28, 0x29, 0x1003};
    for (U i = 0; i < COUNT(types); i++) {
        reset();
        record(GetLocaleInfoW(Japanese, Stock | types[i], data.w, 85), 5);
    }
    done();
}
