// Show-state observations on an original, initially hidden WS_POPUP.
// Log geometry separately from message ordering. The host work area is
// a property of the reference machine, not a constant of the PE.
#include "../wpbase/api.h"
API int OpenIcon(H);
API int CloseWindow(H);
enum { Close = 12, Open = 13 };
static int command(H h, U action) {
    if (action == Close)
        return CloseWindow(h);
    if (action == Open)
        return OpenIcon(h);
    return ShowWindow(h, action);
}
static void sample(H h, U action) {
    OBS(command(h, action));
    snapshot(h, 0);
    Rect r;
    CHECK(GetWindowRect(h, &r), 51);
    note(r.x);
    note(r.y);
    note(r.right);
    note(r.bottom);
    note(GetWindowLongW(h, -16));
    U info[15];
    info[0] = sizeof info;
    CHECK(GetWindowInfo(h, info), 52);
    note(info[9]);
    note(info[10]);
    note(info[12]);
    note(info[13]);
}
static inline void series(U a, U b, U c) {
    H h = begin();
    sample(h, a);
    sample(h, b);
    sample(h, c);
    finish_tree(h);
}
static int recording;
static Word handler(H h, U m, Word w, Word l) {
    // Exclude focus changes that depend on unrelated queues on the
    // reference desktop. Record only nested position notifications.
    if (recording && (m == 3 || m == 5 || m == 24 || m == 36 || m == 70 || m == 71 || m == 131)) {
        note(m);
        note((U)w);
        note(m == 70 || m == 71 ? ((const U *)l)[8] : m == 3 || m == 5 ? (U)l : 0);
        note((U)GetWindowLongW(h, -16));
    }
    return DefWindowProcW(h, m, w, l);
}
static inline void trace(U initial, U action) {
    setup(parent_name, handler, 0, 0);
    H h = make(parent_name);
    CHECK(h, 53);
    if (initial)
        command(h, initial);
    recording = 1;
    OBS(command(h, action));
    recording = 0;
    CHECK(DestroyWindow(h), 54);
    CHECK(UnregisterClassW(parent_name, owner()), 55);
    done();
}
