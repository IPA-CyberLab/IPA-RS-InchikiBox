// Distinguish conversion length from the extent written, including
// key-up and nonprinting inputs, on a caller-provided key-state table.
#include "../keyconvert/api.h"
static B state[256];
static H layout;
static void bounds(U key, U release, U flags) {
    U scan = MapVirtualKeyExW(key, 0, layout) | release;
    for (int n = 1; n <= 6; n += n == 1 ? 2 : 3) {
        W a[7], b[7];
        for (int j = 0; j < 7; ++j)
            a[j] = b[j] = 35;
        int r = ToUnicode(key, scan, state, a, n, flags);
        int t = ToUnicodeEx(key, scan, state, b, n, flags, layout);
        U zeros = 0, same = r == t;
        for (int j = 0; j < 7; ++j) {
            if (a[j] != b[j])
                same = 0;
            if (!a[j])
                zeros |= 1u << j;
            CHECK(j < n || (a[j] == 35 && b[j] == 35), 3);
        }
        field((W)r);
        field(a[0]);
        field(zeros);
        field(same);
    }
    W w = 0x2345, e = 0x2345;
    int r = ToAscii(key, scan, state, &w, 0);
    int t = ToAsciiEx(key, scan, state, &e, 0, layout);
    field((W)r);
    field(w);
    field(r == t && w == e);
}
void start(void) {
    layout = GetKeyboardLayout(0);
    CHECK(layout, 2);
    bounds('A', 0, 4);
    bounds(0x71, 0, 4);
    bounds('A', 0x8000, 4);
    bounds('A', 0x8000, 6);
    finish(0);
}
