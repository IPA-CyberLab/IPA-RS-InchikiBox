// Collect adjacent DPI values as one record. This exposes discontinuities
// caused by integer rounding, minimum sizes and selection of cursor resources.
#include "../dzbase/api.h"
static inline void sweep(U start) {
    const int indices[] = {13, 28, 29, 30, 31, 32, 49, 71, 92};
    for (U dpi = start; dpi < start + 10; dpi++) {
        for (U j = 0; j < COUNT(indices); j++)
            note(GetSystemMetricsForDpi(indices[j], dpi));
    }
    done();
}
static inline void first_metric(int first) {
    int indices[] = {first, 0, 1, 4, 15, 28, 30, 31, 32, 51, 52, 53, 55, 71, 92, 30};
    for (U i = 0; i < COUNT(indices); i++)
        OBS(GetSystemMetrics(indices[i]));
    for (U i = 0; i < COUNT(indices); i++)
        OBS(GetSystemMetricsForDpi(indices[i], 168));
    done();
}
static inline void nonclient(U dpi) {
    const U styles[] = {0,           0x00c00000,  0x00cf0000,  0x80000000u, 0x80040000u,
                        0x80400000u, 0x80800000u, 0x80c00000u, 0x80c40000u, 0x80cc0000u,
                        0x80440000u, 0x80840000u, 0x40000000u, 0x40c00000u};
    const U modes[] = {0, 0x80, 0x20000};
    for (U i = 0; i < COUNT(styles); i++)
        for (U j = 0; j < COUNT(modes); j++) {
            Rect r = {0, 0, 80, 60};
            CHECK(AdjustWindowRectExForDpi(&r, styles[i], 0, modes[j], dpi), 79);
            note(-r.x);
            note(r.x - r.y);
        }
    done();
}
