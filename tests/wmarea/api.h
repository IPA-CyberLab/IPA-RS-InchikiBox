// Monitor handles are session-specific. Compare identity against the
// primary monitor, plus the returned geometry, status and error codes.
#include "../wpbase/api.h"
typedef int (*Visit)(H, H, Rect *, Word);
API H MonitorFromWindow(H, U);
API H MonitorFromPoint(Point, U);
API H MonitorFromRect(const Rect *, U);
API int GetMonitorInfoA(H, void *);
API int GetMonitorInfoW(H, void *);
API int EnumDisplayMonitors(H, const Rect *, Visit, Word);
API int SystemParametersInfoW(U, U, void *, U);
API int GetSystemMetrics(int);
static H primary;
static int width, height;
static inline void init_monitors(void) {
    width = GetSystemMetrics(0);
    height = GetSystemMetrics(1);
    CHECK(width > 0 && height > 0, 60);
    primary = MonitorFromPoint((Point){0, 0}, 1);
    CHECK(primary, 61);
}
static inline void box(const Rect *p) {
    note(p->x);
    note(p->y);
    note(p->right);
    note(p->bottom);
}
static inline void identity(H m) {
    U err = GetLastError();
    note(!m ? 0 : m == primary ? 1 : 2);
    note(err);
}
static inline void points(U mode) {
    init_monitors();
    Point p[] = {
        {0, 0},      {width - 1, height - 1},    {width, height - 1},      {-1, 12}, {255, -1},
        {0, height}, {width + 35, height + 100}, {-2147483647, 2147483647}};
    for (U i = 0; i < COUNT(p); i++) {
        SetLastError(MARK);
        identity(MonitorFromPoint(p[i], mode));
    }
    done();
}
static inline void areas(U mode) {
    init_monitors();
    Rect r[] = {{0, 0, width, height},
                {10, 20, 11, 21},
                {10, 20, 10, 20},
                {0, 0, 0, 0},
                {20, 20, 10, 10},
                {-1, 4, 0, 5},
                {-1, -1, 1, 1},
                {0, -20, 24, 0},
                {width, 8, width + 12, 10},
                {-15, -15, width + 1, height + 1},
                {-32000, -32000, -31840, -31972}};
    for (U i = 0; i < COUNT(r); i++) {
        SetLastError(MARK);
        identity(MonitorFromRect(r + i, mode));
        box(r + i);
    }
    done();
}
static inline void views(U mode) {
    init_monitors();
    H h = begin();
    H c = item(h, 1);
    H objects[] = {0, GetDesktopWindow(), h, c, (H)(Word)0x12345678};
    for (U i = 0; i < COUNT(objects); i++) {
        SetLastError(MARK);
        identity(MonitorFromWindow(objects[i], mode));
    }
    int x[] = {-256, -128, -127, 0, width - 1, width, width + 1};
    for (U i = 0; i < COUNT(x); i++) {
        CHECK(MoveWindow(h, x[i], 4, 128, 72, 0), 62);
        SetLastError(MARK);
        identity(MonitorFromWindow(h, mode));
    }
    CHECK(MoveWindow(h, 10, 4, 128, 72, 0), 63);
    ShowWindow(h, 7);
    SetLastError(MARK);
    identity(MonitorFromWindow(h, mode));
    finish_tree(h);
}
static inline void description(U ansi, U size, int wrong) {
    init_monitors();
    U m[28];
    for (U i = 0; i < COUNT(m); i++)
        m[i] = MARK + i;
    m[0] = size;
    H h = wrong ? (H)(Word)0x12345678 : primary;
    OBS(ansi ? GetMonitorInfoA(h, m) : GetMonitorInfoW(h, m));
    for (U i = 0; i < COUNT(m); i++)
        note(m[i]);
    done();
}
static int stop;
static int visit(H monitor, H dc, Rect *area, Word context) {
    note(monitor == primary);
    note(dc != 0);
    both(context);
    box(area);
    return !stop;
}
static inline void enumeration(U clipped, U cancel) {
    init_monitors();
    static const Word value = 0x1234abcdfedf7654ull;
    Rect r[] = {{4, 8, 16, 44},
                {-12, -1, 6, 9},
                {width - 1, height - 1, width + 100, height + 12},
                {0, 0, 0, 0},
                {width, 4, width + 6, 12},
                {20, 20, 10, 10}};
    stop = cancel;
    OBS(EnumDisplayMonitors(0, 0, visit, value));
    if (clipped)
        for (U i = 0; i < COUNT(r); i++) {
            OBS(EnumDisplayMonitors(0, r + i, visit, value + i));
            box(r + i);
        }
    done();
}
static inline void work(void) {
    init_monitors();
    note(width);
    note(height);
    Rect r = {(int)MARK, 0, 0, 1};
    OBS(SystemParametersInfoW(48, 0, &r, 0));
    box(&r);
    OBS(SystemParametersInfoW(48, sizeof r, &r, 0));
    box(&r);
    const int metrics[] = {0, 1, 76, 77, 78, 79, 80, 81};
    for (U i = 0; i < COUNT(metrics); i++) {
        note(metrics[i]);
        OBS(GetSystemMetrics(metrics[i]));
    }
    done();
}
