#include "api.h"
static U enabled;
static Word proc(H h, U m, Word w, Word l) {
    if (enabled && (m == 7 || m == 8 || m == 6)) {
        note(m + (number(h) << 8));
        note(pack(m == 6 ? (H)l : (H)w, GetFocus(), GetActiveWindow(), 0));
    }
    return DefWindowProcW(h, m, w, l);
}
static void inspect(H prior) {
    static Info data;
    data.bytes = sizeof data;
    CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &data), 7);
    note(pack(prior, GetFocus(), GetActiveWindow(), data.focus));
    note(pack(data.active, data.capture, 0, 0));
}
void start(void) {
    H r = open_view(proc), a = shown(r, 10), b = shown(r, 20), g = shown(a, 30);
    ShowWindow(r, 8);
    enabled = 1;
    inspect(0);
    inspect(SetFocus(a));
    inspect(SetFocus(a));
    inspect(SetFocus(g));
    inspect(SetFocus(b));
    inspect(SetFocus(r));
    inspect(SetFocus(0));
    inspect(SetFocus(0));
    inspect(SetActiveWindow(a));
    inspect(SetFocus(g));
    CHECK(DestroyWindow(g), 8);
    inspect(0);
    inspect(SetFocus(b));
    CHECK(DestroyWindow(b), 9);
    inspect(0);
    enabled = 0;
    finish_tree(r);
}
