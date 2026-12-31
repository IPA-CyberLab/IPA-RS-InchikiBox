// Ask about fixed scan codes only, without reading or changing user input.
// Output one UTF-16 hex string per name. A dash represents a missing name.
#include "../editor/windows.h"
typedef unsigned char B;
API H GetStdHandle(U);
#define CHECK(v, e)                                                                                \
    do {                                                                                           \
        if (!(v))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API int GetKeyNameTextW(U, W *, int);
API int GetKeyNameTextA(U, char *, int);
static char names[3500];
static U used;
static void name(U scan) {
    U bits = (scan << 16) | 0xc0000001;
    W w[40], w2[40];
    char a[80];
    w[39] = w2[39] = 0x7601;
    a[79] = 42;
    int n = GetKeyNameTextW(bits, w, 39);
    int na = GetKeyNameTextA(bits, a, 79);
    CHECK(n >= 0 && n < 39 && na >= 0 && na < 79, 2);
    CHECK(w[39] == 0x7601 && a[79] == 42, 3);
    CHECK(!n || !w[n], 4);
    CHECK(!na || !a[na], 5);
    CHECK(GetKeyNameTextW(scan << 16, w2, 39) == n && w2[39] == 0x7601, 6);
    U ascii = 1;
    for (int i = 0; i < n; i++) {
        CHECK(w2[i] == w[i] && w[i], 7);
        if (w[i] > 127)
            ascii = 0;
    }
    if (ascii) {
        CHECK(n == na, 8);
        for (int i = 0; i < n; i++)
            CHECK(w[i] == (B)a[i], 9);
    }
    CHECK(used + 2 + (U)n * 4 <= sizeof names, 10);
    if (used)
        names[used++] = ',';
    if (!n)
        names[used++] = '-';
    for (int i = 0; i < n; i++)
        for (int shift = 12; shift >= 0; shift -= 4)
            names[used++] = "0123456789abcdef"[(w[i] >> shift) & 15];
}
void start(void) {
    static const W scans[] = {
        0x01,  0x0e,  0x0f,  0x1c,  0x11c, 0x1d,  0x11d, 0x21d, 0x31d, 0x2a,  0x36,  0x22a,
        0x236, 0x38,  0x138, 0x238, 0x338, 0x39,  0x3a,  0x45,  0x145, 0x46,  0x137, 0x15b,
        0x15c, 0x15d, 0x147, 0x148, 0x149, 0x14b, 0x14d, 0x14f, 0x150, 0x151, 0x152, 0x153,
        0x135, 0x37,  0x47,  0x48,  0x49,  0x4a,  0x4b,  0x4c,  0x4d,  0x4e,  0x4f,  0x50,
        0x51,  0x52,  0x53,  0x3b,  0x44,  0x57,  0x58,  0x64,  0x6e,  0x76,  0x1e,  0x2c,
        0x02,  0x0b,  0x0c,  0x0d,  0x1a,  0x1b,  0x27,  0x28,  0x2b,  0x33,  0x34,  0x35};
    for (U i = 0; i < sizeof scans / sizeof *scans; i++)
        name(scans[i]);
    U count = 0;
    CHECK(WriteFile(GetStdHandle(-11), names, used, &count, 0) && count == used, 11);
    ExitProcess(0);
}
