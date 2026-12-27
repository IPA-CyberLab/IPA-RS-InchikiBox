// Additional Win64 observations of our own popup. Record only identity
// relationships, never any foreign window titles or handles.
#include "../wqbase/api.h"
API H GetActiveWindow(void);
API H GetFocus(void);
API H GetForegroundWindow(void);
API int GetSystemMetrics(int);
static void capture_state(H h) {
    U info[15], place[11];
    Rect r;
    info[0] = sizeof info;
    place[0] = sizeof place;
    CHECK(GetWindowInfo(h, info) && GetWindowPlacement(h, place) && GetClientRect(h, &r), 61);
    note(GetActiveWindow() == h);
    note(GetFocus() == h);
    note(GetForegroundWindow() == h);
    note(r.x);
    note(r.y);
    note(r.right);
    note(r.bottom);
    note(GetWindowLongW(h, -16));
    note(GetWindowLongW(h, -20));
    for (U i = 1; i < 12; i++)
        note(info[i]);
    for (U i = 1; i < 11; i++)
        note(place[i]);
}
static inline void pair(U a, U b) {
    H h = begin();
    OBS(command(h, a));
    capture_state(h);
    OBS(command(h, b));
    capture_state(h);
    finish_tree(h);
}
static inline void place_state(U a, U b, U flags) {
    H h = begin();
    if (a)
        command(h, a);
    U p[11] = {sizeof p, flags, b, 29, 33, 41, 49, 24, 25, 124, 88};
    OBS(SetWindowPlacement(h, p));
    capture_state(h);
    OBS(command(h, 9));
    capture_state(h);
    finish_tree(h);
}
static int adjust;
static Word sizing(H h, U m, Word w, Word l) {
    if (m == 36) {
        U *p = (U *)l;
        note(m);
        for (U i = 0; i < 10; i++)
            note(p[i]);
        if (adjust) {
            p[2] = 136;
            p[3] = 81;
            p[4] = 12;
            p[5] = 14;
        }
    }
    return DefWindowProcW(h, m, w, l);
}
static inline void maximize(U start, U modify) {
    setup(parent_name, sizing, 0, 0);
    H h = make(parent_name);
    CHECK(h, 63);
    if (start)
        ShowWindow(h, start);
    adjust = modify;
    OBS(ShowWindow(h, 3));
    capture_state(h);
    OBS(ShowWindow(h, 9));
    capture_state(h);
    CHECK(DestroyWindow(h) && UnregisterClassW(parent_name, owner()), 64);
    done();
}
static inline void measure(void) {
    const int keys[] = {0,  1,  28, 29, 32, 33, 34, 35, 47, 48, 57, 58,
                        59, 60, 61, 62, 76, 77, 78, 79, 80, 81, 92};
    for (U i = 0; i < COUNT(keys); i++) {
        note(keys[i]);
        OBS(GetSystemMetrics(keys[i]));
    }
    done();
}
