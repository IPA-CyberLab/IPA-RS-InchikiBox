#include "../childfocus/api.h"
static int enabled;
static Word proc(H h, U m, Word w, Word l) {
    if (enabled && (m == 0x215 || m == 0x1f || m == 2))
        note(m | (number(h) << 12) | (number(GetCapture()) << 18) | (number((H)l) << 24));
    return DefWindowProcW(h, m, w, l);
}
static void inspect(U previous) {
    static Info data;
    data.bytes = sizeof data;
    CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &data), 7);
    note(previous + (number(GetCapture()) << 8) + (number(data.capture) << 16));
}
void start(void) {
    H r = open_view(proc), a = shown(r, 10), b = shown(r, 20);
    ShowWindow(r, 8);
    enabled = 1;
    inspect(0);
    inspect(!!ReleaseCapture());
    inspect(number(SetCapture(a)));
    inspect(number(SetCapture(a)));
    inspect(number(SetCapture(b)));
    inspect(number(SetCapture(r)));
    inspect(!!ReleaseCapture());
    inspect(!!ReleaseCapture());
    inspect(number(SetCapture(a)));
    inspect(!!EnableWindow(a, 0));
    inspect(number(SetCapture(a)));
    inspect(!!DestroyWindow(a));
    inspect(number(SetCapture(b)));
    inspect(!!ShowWindow(b, 0));
    inspect(!!DestroyWindow(b));
    inspect(!!ReleaseCapture());
    enabled = 0;
    finish_tree(r);
}
