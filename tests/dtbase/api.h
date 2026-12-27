// Modal loops must keep running the owning thread's timers. The probe
// targets only its own dialog or popup. It does not inject global input.
#include "../tkbase/api.h"
API Word DialogBoxIndirectParamW(H, const void *, H, Proc, Word);
API int EndDialog(H, Word);
enum { InitDialog = 0x110, Timer = 0x113, Repost = 0x8051, TickId = 413 };
#define FINAL_VALUE 0x4674000800000000ull
static H own;
static U config, wait_ms, turns, got_post;
static Word clock_id;
enum {
    PopupClock = 1,
    NoWindow = 2,
    ViaMessage = 4,
    Multiple = 8,
    Replace = 16,
    PostClose = 32,
    Earlier = 64
};
static void act(H h, U msg, Word id, U now) {
    (void)now;
    CHECK(h == ((config & NoWindow) ? 0 : own) && msg == Timer && id == clock_id, 71);
    note(++turns);
    note(h == own);
    note(msg);
    if (config & Earlier)
        CHECK(got_post, 72);
    if ((config & Multiple) && turns < 3)
        return;
    CHECK(KillTimer(h, id), 73);
    clock_id = 0;
    if (config & PostClose)
        CHECK(PostMessageW(own, config & PopupClock ? 256 : Repost, 27, 1), 74);
    else if (config & PopupClock)
        CHECK(EndMenu(), 75);
    else
        CHECK(EndDialog(own, FINAL_VALUE + turns), 76);
}
static void arm_clock(H h) {
    own = h;
    H target = config & NoWindow ? 0 : h;
    Word id = target ? TickId : 0;
    if (config & Replace)
        CHECK(SetTimer(h, id, 2000, 0) == id, 77);
    clock_id = SetTimer(target, id, wait_ms, (config & ViaMessage) ? 0 : act);
    CHECK(clock_id && (!target || clock_id == id), 78);
    if (config & Earlier)
        CHECK(PostMessageW(h, Repost, 11, 0), 79);
}
static Word timed(H h, U m, Word a, Word b) {
    if (m == InitDialog && !(config & PopupClock)) {
        arm_clock(h);
        return 1;
    }
    if (m == Repost) {
        note(a);
        if (a == 11)
            got_post = 1;
        else
            CHECK(EndDialog(h, FINAL_VALUE + 100 + turns), 80);
        return 1;
    }
    if (m == Timer && a == clock_id) {
        CHECK(!b && (config & ViaMessage), 81);
        act(h, m, a, 0);
        return 1;
    }
    if (config & PopupClock)
        return DefWindowProcW(h, m, a, b);
    return 0;
}
static inline void timed_loop(U options, U interval) {
    config = options;
    wait_ms = interval;
    if (config & PopupClock) {
        setup(parent_name, timed, 0, 0);
        H h =
            CreateWindowExW(0, parent_name, L"操作", MainStyle, 64, 48, 420, 260, 0, 0, owner(), 0);
        CHECK(h, 82);
        ShowWindow(h, 1);
        H menu = make_menu(1);
        CHECK(AppendMenuW(menu, 0, 45, L"読込"), 83);
        arm_clock(h);
        note(TrackPopupMenuEx(menu, ReturnId, 123, 95, h, 0));
        CHECK(!clock_id && turns && DestroyMenu(menu), 84);
        finish_frame(h);
    } else {
        static const W
            __declspec(align(4)) layout[] = {0, 0x8000, 0, 0, 0, 16, 16, 72, 36, 0, 0, L'時', 0};
        Word result = DialogBoxIndirectParamW(owner(), layout, 0, timed, 0);
        CHECK(!clock_id && turns &&
                  result == FINAL_VALUE + turns + ((config & PostClose) ? 100 : 0),
              85);
        both(result);
        note(turns);
        done();
    }
}
