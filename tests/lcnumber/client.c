#include "../localeid/api.h"
void start(void) {
    U types[] = {1,    5,    9,    10,   11,     0x11,   0x12,   0x13,   0x19, 0x1a,
                 0x1b, 0x21, 0x23, 0x25, 0x1004, 0x1009, 0x100c, 0x100d, 0x5c, 0x999};
    for (U i = 0; i < COUNT(types); i++) {
        reset();
        record(GetLocaleInfoW(Japanese, Stock | Number | types[i], data.w, 4), 2);
    }
    for (int cap = 0; cap <= 2; cap++) {
        reset();
        record(GetLocaleInfoEx(L"ja-JP", 0x1004 | Number, data.w, cap), 2);
    }
    done();
}
