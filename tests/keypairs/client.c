// Observe unmodified and shifted scan positions independently of the
// host keyboard. Do not inject events or change the input language.
#include "../keyconvert/api.h"
static B state[256];
void start(void) {
    const B scans[] = {2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12,  13,
                       26, 27, 39, 40, 41, 43, 51, 52, 53, 86, 115, 125};
    H layout = GetKeyboardLayout(0);
    CHECK(layout, 2);
    field((W)(Word)layout);
    field(GetKeyboardType(0));
    for (U i = 0; i < sizeof scans; i++) {
        U scan = scans[i], key = MapVirtualKeyExW(scan, 3, layout);
        field(scan);
        field(key);
        for (U shift = 0; shift < 2; shift++) {
            state[16] = state[0xa0] = shift ? 128 : 0;
            W w[3] = {0, 0, 0x3210};
            int n = key ? ToUnicodeEx(key, scan, state, w, 2, 4, layout) : 0;
            CHECK(w[2] == 0x3210, 3);
            field(n == 1 ? w[0] : n == 0 ? 0 : 65535);
        }
    }
    finish(0);
}
