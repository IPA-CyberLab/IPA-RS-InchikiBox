// All posted messages name this process's own window. No global input,
// cursor movement, foreign menu handles or interaction with other apps.
#include "../msbase/api.h"
API int TrackPopupMenu(H, U, int, int, int, H, const Rect *);
API int TrackPopupMenuEx(H, U, int, int, H, const void *);
API int EndMenu(void);
API Word SetTimer(H, Word, U, void (*)(H, U, Word, U));
API int KillTimer(H, Word);
enum {
    EnterLoop = 0x211,
    ExitLoop = 0x212,
    Init = 0x116,
    Select = 0x11f,
    Uninit = 0x125,
    Command = 0x111,
    Chosen = 0x126,
    ReturnId = 256,
    Silent = 128
};
static H root_menu, other_menu;
static U recording, stop_at, timed_out;
static U token(Word h) {
    return !h ? 0 : (H)h == root_menu ? 1 : (H)h == other_menu ? 2 : 3;
}
static Word trace_popup(H h, U msg, Word a, Word b) {
    if (recording) {
        if (msg == EnterLoop || msg == ExitLoop || msg == Init || msg == InitPopup ||
            msg == Uninit) {
            note(msg);
            note(msg == EnterLoop || msg == ExitLoop ? a : token(a));
            note(b);
            if (msg == stop_at) {
                stop_at = 0;
                OBS(EndMenu());
            }
        }
        if (msg == Select) {
            note(msg);
            note(a);
            note(token(b));
        }
        if (msg == Command || msg == Chosen) {
            note(msg);
            note(a);
            note(token(b));
            return 1;
        }
    }
    return DefWindowProcW(h, msg, a, b);
}
static void guard(H h, U msg, Word id, U now) {
    (void)h;
    (void)msg;
    (void)id;
    (void)now;
    timed_out = 1;
    EndMenu();
}
static void press(H h, U key) {
    CHECK(PostMessageW(h, 256, key, 1), 64);
}
static inline void popup_trace(int extended, U flags, U how) {
    setup(parent_name, trace_popup, 0, 0);
    H h = CreateWindowExW(0, parent_name, L"操作の記録", MainStyle, 64, 48, 420, 260, 0, 0, owner(),
                          0);
    CHECK(h, 61);
    ShowWindow(h, 1);
    root_menu = make_menu(1);
    other_menu = make_menu(1);
    CHECK(AppendMenuW(root_menu, 0, 451, L"新規(&N)") && AppendMenuW(root_menu, Divider, 0, 0) &&
              AppendMenuW(root_menu, Nested, (Word)other_menu, L"最近(&R)") &&
              AppendMenuW(other_menu, 0, 452, L"文書(&D)") &&
              AppendMenuW(root_menu, Gray, 453, L"休止(&P)"),
          62);
    OBS(EndMenu());
    if (how == 1 || how == 2 || how == 3)
        stop_at = how == 1 ? EnterLoop : how == 2 ? Init : InitPopup;
    if (how == 4 || how == 5) {
        press(h, 40);
        if (how == 5) {
            press(h, 40);
            press(h, 39);
        }
        press(h, 13);
    }
    if (how == 6) {
        press(h, 38);
        press(h, 13);
    }
    if (how == 7)
        CHECK(PostMessageW(h, 0x1f, 0, 0), 65);
    if (how == 8)
        press(h, 'N');
    press(h, 27);
    CHECK(SetTimer(h, 94, 900, guard), 66);
    recording = 1;
    OBS(extended ? TrackPopupMenuEx(root_menu, flags, 123, 95, h, 0)
                 : TrackPopupMenu(root_menu, flags, 123, 95, 0, h, 0));
    recording = 0;
    CHECK(KillTimer(h, 94), 67);
    note(timed_out);
    Message msg;
    int posted = PeekMessageW(&msg, h, Command, Command, 1);
    note(posted);
    if (posted) {
        note(msg.wp);
        note(msg.lp);
    }
    OBS(EndMenu());
    OBS(IsMenu(root_menu));
    OBS(DestroyMenu(root_menu));
    finish_frame(h);
}
