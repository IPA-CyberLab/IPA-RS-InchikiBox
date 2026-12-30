// Observe focus during *shown* modal windows. In manual mode check both
// the button result and the application's explicit WM_SETFOCUS handler.
#include "../ownerbox/dialog.h"
static const W title[] = L"文書の編集";
static const W message[] = L"変更を保存しますか？";
static const W ask[] = L"保存の確認";
static const W text[] = L"会議は午後三時";
static int named(H w, const W *name) {
    W value[32];
    int n = GetWindowTextW(w, value, COUNT(value));
    if (!n)
        return 0;
    for (int i = 0; i <= n; i++) {
        if (value[i] != name[i])
            return 0;
        if (!name[i])
            return i == n;
    }
    return 0;
}
static H root, field, popup;
static int tracking, redirect, custom;
static Q timer;
static D order, events, attempts;
static D target(H w) {
    return !w                               ? 0
           : w == root                      ? 1
           : w == field                     ? 2
           : w == popup                     ? 3
           : popup && GetParent(w) == popup ? 4
                                            : 5;
}
static void collect(void) {
    note(target(GetFocus()));
    note(target(GetActiveWindow()));
    note(target(GetWindow(root, 6)));
    note(target(GetLastActivePopup(root)));
    note(IsWindowEnabled(root) != 0);
}
static Q window(H h, D msg, Q wp, Q lp) {
    if (tracking) {
        unsigned code = msg == 0x1f ? 1
                        : msg == 10 ? wp ? 3 : 2
                        : msg == 6  ? ((W)wp ? 5 : 4)
                        : msg == 7  ? 6
                        : msg == 8  ? 7
                                    : 0;
        if (code) {
            events++;
            order = (order << 4) | code;
        }
    }
    if (msg == 7 && redirect && field && IsWindowEnabled(h))
        SetFocus(field);
    return DefWindowProcW(h, msg, wp, lp);
}
static Q init(H h, D msg, Q wp, Q lp) {
    (void)wp;
    (void)lp;
    if (msg == 0x110) {
        popup = h;
        collect();
        return 1;
    }
    return 0;
}
static void drive(H h, D msg, Q id, D tick) {
    (void)tick;
    CHECK(!h && msg == 0x113 && id == timer && ++attempts < 50, 20);
    H d = GetActiveWindow();
    if (!d || d == root || !IsWindowVisible(d) || GetWindow(d, 4) != root)
        return;
    if (custom ? d != popup : (!named(d, ask) || !GetFocus()))
        return;
    CHECK(KillTimer(0, id), 21);
    timer = 0;
    popup = d;
    collect();
    if (custom) {
        CHECK(EndDialog(d, 564), 22);
    } else {
        H yes = GetDlgItem(d, 6);
        CHECK(yes && GetParent(yes) == d && PostMessageW(d, 0x111, 6, (Q)yes), 23);
    }
}
void start(void) {
    H instance = GetModuleHandleW(0);
    Class c = {.proc = window, .instance = instance, .brush = (H)16, .name = L"OwnedShown"};
    CHECK(RegisterClassW(&c), 1);
    root = CreateWindowExW(0, c.name, title, 0x10cf0000, 54, 42, 530, 226, 0, 0, instance, 0);
    CHECK(root, 2);
    field =
        CreateWindowExW(0, L"EDIT", text, 0x50810080, 24, 22, 318, 30, root, (H)21, instance, 0);
    CHECK(field, 3);
    SetFocus(field);
    UpdateWindow(root);
    UpdateWindow(field);
    CHECK(GetFocus() == field, 4);
    const W *p = GetCommandLineW();
    while (*p)
        p++;
    if (p != GetCommandLineW() && p[-1] == '!') {
        redirect = 1;
        int answer = MessageBoxW(root, message, ask, 0x24);
        CHECK(answer == 6 || answer == 7, 24);
        CHECK(IsWindowEnabled(root) && GetFocus() == field && named(field, text), 25);
        CHECK(DestroyWindow(root), 26);
        ExitProcess(answer);
    }
    for (custom = 0; custom <= 1; custom++) {
        for (redirect = 0; redirect <= 1; redirect++) {
            popup = 0;
            SetFocus(field);
            CHECK(GetFocus() == field, 5);
            timer = SetTimer(0, 0, 60, drive);
            CHECK(timer, 8);
            order = events = attempts = 0;
            tracking = 1;
            static const Template box = {
                .style = 0x80c80880, .width = 112, .height = 52, .title = L"確認"};
            Q result = custom ? DialogBoxIndirectParamW(instance, &box, root, init, 0)
                              : (D)MessageBoxW(root, message, ask, 0x24);
            tracking = 0;
            CHECK(!timer, 9);
            note(result);
            note(events);
            note(order);
            note(!IsWindow(popup));
            collect();
        }
    }
    CHECK(DestroyWindow(root), 10);
    finish();
}
