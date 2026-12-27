// Observe DefWindowProc via an actual WM_SYSCOMMAND sent to our popup.
// Block close in the application on one path, in lieu of a modal prompt.
#include "../wrbase/api.h"
enum { Sys = 0x112, Min = 0xf020, Max = 0xf030, End = 0xf060, Restore = 0xf120 };
static U intercept, called, closed;
static Word command_proc(H h, U m, Word wp, Word lp) {
    if (m == Sys) {
        called++;
        if (intercept == 1)
            return 43;
    }
    if (m == 16) {
        closed++;
        if (intercept == 2)
            return 45;
    }
    return DefWindowProcW(h, m, wp, lp);
}
static inline void act(U show, U first, U second, U block) {
    setup(parent_name, command_proc, 0, 0);
    H h = make(parent_name);
    CHECK(h, 80);
    if (show)
        ShowWindow(h, show);
    intercept = block;
    U cmds[2] = {first, second};
    for (U i = 0; i < 2 && cmds[i]; i++) {
        OBS(SendMessageW(h, Sys, cmds[i], 0));
        note(called);
        note(closed);
        int valid = IsWindow(h);
        note(!!valid);
        if (!valid)
            break;
        capture_state(h);
    }
    if (IsWindow(h))
        CHECK(DestroyWindow(h), 81);
    CHECK(UnregisterClassW(parent_name, owner()), 82);
    done();
}
