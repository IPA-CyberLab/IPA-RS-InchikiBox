// Window and frame metrics with no DPI-awareness manifest or process override.
#include "../wpbase/api.h"
API U GetDpiForSystem(void);
API U GetDpiForWindow(H);
API int GetSystemMetrics(int);
API int GetSystemMetricsForDpi(int, U);
API int AdjustWindowRect(Rect *, U, int);
API int AdjustWindowRectEx(Rect *, U, int, U);
API int AdjustWindowRectExForDpi(Rect *, U, int, U, U);
#define Legacy 0xfffffffeu
#define Plain 0xffffffffu
static inline void awareness(void) {
    OBS(GetDpiForSystem());
    OBS(GetDpiForWindow(0));
    OBS(GetDpiForWindow((H)(Word)0x12345678));
    OBS(GetDpiForWindow(GetDesktopWindow()));
    H h = begin(), c = item(h, 1);
    OBS(GetDpiForWindow(h));
    OBS(GetDpiForWindow(c));
    CHECK(DestroyWindow(c), 81);
    OBS(GetDpiForWindow(c));
    finish_tree(h);
}
static inline void dimensions(U dpi) {
    const int codes[] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15,
                         20, 21, 28, 29, 30, 31, 32, 33, 34, 35, 47, 48, 49, 50, 51, 52,
                         53, 54, 55, 57, 58, 59, 60, 61, 62, 71, 72, 78, 79, 92};
    note(dpi);
    for (U i = 0; i < COUNT(codes); i++) {
        if (dpi == Plain) {
            OBS(GetSystemMetrics(codes[i]));
        } else {
            OBS(GetSystemMetricsForDpi(codes[i], dpi));
        }
    }
    done();
}
static inline void frame(U dpi, U special) {
    const U standard[] = {0,        0x80000000, 0x40000000, 0x800000, 0x400000,
                          0xc00000, 0x40000,    0x840000,   0x440000, 0xc40000,
                          0xcf0000, 0x80c00000, 0x100000,   0x300000, 0x40c40000};
    const U extra[] = {0,     1,     4,     8,       0x10,    0x80,     0x100,  0x180,
                       0x200, 0x201, 0x300, 0x20000, 0x20200, 0x400000, 0x40100};
    note(dpi);
    for (U i = 0; i < COUNT(standard); i++) {
        Rect r = {11, -8, 143, 72};
        U style = special ? (special == 1   ? 0x80000000
                             : special == 2 ? 0xcf0000
                                            : 0x40000000)
                          : standard[i];
        U ex = special ? extra[i] : 0;
        int menu = special ? special == 3 : i == 10 || i == 11 || i == 14;
        if (dpi == Plain) {
            OBS(AdjustWindowRect(&r, style, menu));
        } else if (dpi == Legacy) {
            OBS(AdjustWindowRectEx(&r, style, menu, ex));
        } else {
            OBS(AdjustWindowRectExForDpi(&r, style, menu, ex, dpi));
        }
        note(r.x);
        note(r.y);
        note(r.right);
        note(r.bottom);
    }
    done();
}
