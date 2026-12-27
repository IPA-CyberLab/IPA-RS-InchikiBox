// Minimal reproducer for the first bxbase failure on both reference ISAs.
// Observe every child of our MB_OK, then press Enter on the focused child.
// In particular, do not assume its HWND can be looked up with IDOK.
#include "../btnclass/api.h"
API Word SetTimer(H, Word, U, void (*)(H, U, Word, U));
API int KillTimer(H, Word);
API int MessageBoxW(H, const W *, const W *, U);
static Word clock_id;
static H box;
static unsigned attempts;
static const W heading[] = L"保存の確認";
static void check_box(H w, U msg, Word id, U time) {
    (void)time;
    CHECK(!w && msg == 0x113 && id == clock_id && ++attempts < 36, 61);
    H h = GetActiveWindow();
    if (!h)
        return;
    U pid = 0;
    W text[64];
    CHECK(GetWindowThreadProcessId(h, &pid) && pid == GetCurrentProcessId(), 62);
    CHECK(GetClassNameW(h, text, 64) && equal(text, L"#32770"), 63);
    CHECK(GetWindowTextW(h, text, 64) && equal(text, heading), 64);
    H focus = GetFocus();
    if (!focus || !IsWindowVisible(h) || !IsChild(h, focus))
        return;
    CHECK(KillTimer(0, id), 65);
    clock_id = 0;
    box = h;
    note(GetDlgCtrlID(focus));
    note(SendMessageW(h, 0x400, 0, 0));
    note(GetDlgItem(h, 1) != 0);
    note(GetDlgItem(h, 2) != 0);
    note(GetDlgItem(h, 0xffff) != 0);
    note(GetDlgItem(h, -1) != 0);
    for (H c = GetWindow(h, 5); c; c = GetWindow(c, 2)) {
        note(GetDlgCtrlID(c));
        note(c == focus);
        note(IsWindowVisible(c) != 0);
        CHECK(GetClassNameW(c, text, 64), 66);
        note(text[0] | 32);
        note(SendMessageW(c, DlgCode, 0, 0));
        note(GetWindowTextW(c, text, 64) > 0);
    }
    CHECK(PostMessageW(focus, 256, 13, 1), 67);
}
void start(void) {
    clock_id = SetTimer(0, 0, 80, check_box);
    CHECK(clock_id, 68);
    int n = MessageBoxW(0, L"保存しますか？", heading, 0);
    CHECK(box && !clock_id && n, 69);
    note(n);
    note(IsWindow(box));
    done();
}
