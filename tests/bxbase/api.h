// Exercise only this PE's own thread queue. A transient dialog is
// identified by process, caption and class before sending it any message.
#include "../btnclass/api.h"
API Word SetTimer(H, Word, U, void (*)(H, U, Word, U));
API int KillTimer(H, Word);
API int MessageBoxW(H, const W *, const W *, U);
API int MessageBoxA(H, const char *, const char *, U);
API int MessageBoxExW(H, const W *, const W *, U, W);
API int MessageBoxExA(H, const char *, const char *, U, W);
typedef struct {
    U size;
    H parent, instance;
    const void *text, *caption;
    U style;
    const void *icon;
    Word help;
    void *callback;
    U language;
} BoxArgs;
_Static_assert(sizeof(BoxArgs) == 80, "MSGBOXPARAMS64");
API int MessageBoxIndirectW(const BoxArgs *);
API int MessageBoxIndirectA(const BoxArgs *);
enum { Basic, Ansi, Ex, ExAnsi, Indirect, IndirectAnsi };
enum { Enter = 13, Escape = 27, CloseBox = 16, TabEnter = 14, RightEnter = 15, Timer = 0x113 };
static U tries, phase, action, narrow;
static Word alarm;
static H seen;
static const W prompt[] = L"変更を保存しますか？";
static const W title[] = L"出荷の確認";
static void handle(H where, U message, Word id, U time) {
    (void)time;
    CHECK(!where && message == Timer && id == alarm && ++tries < 40, 41);
    H h = GetActiveWindow();
    // The modal loop can dispatch a timer while its parent is still hidden.
    if (!h || !IsWindowVisible(h))
        return;
    U pid = 0;
    W buf[64];
    CHECK(GetWindowThreadProcessId(h, &pid) && pid == GetCurrentProcessId(), 42);
    CHECK(GetClassNameW(h, buf, 64) && equal(buf, L"#32770"), 43);
    CHECK(GetWindowTextW(h, buf, 64) && equal(buf, narrow ? L"Confirm" : title), 44);
    if (!phase) {
        seen = h;
        U mask = 0, visible = 0, labels = 0;
        for (U k = 1; k <= 11; k++) {
            H button = GetDlgItem(h, k);
            if (!button)
                continue;
            mask |= 1u << k;
            if (IsWindowVisible(button))
                visible |= 1u << k;
            if (GetWindowTextW(button, buf, 64))
                labels |= 1u << k;
        }
        note(mask);
        note(visible);
        note(labels);
    }
    CHECK(seen == h, 45);
    H focused = GetFocus();
    note(focused ? GetDlgCtrlID(focused) : 0);
    note(SendMessageW(h, 0x400, 0, 0));
    U op = action;
    if (phase++ && (op == TabEnter || op == RightEnter))
        op = Enter;
    CHECK(phase <= 3, 46);
    if (phase > 1 && action != TabEnter && action != RightEnter)
        op = 6;
    if (op == CloseBox) {
        CHECK(PostMessageW(h, 16, 0, 0), 47);
    } else if (op >= 13) {
        CHECK(focused, 48);
        U key = op == TabEnter ? 9 : op == RightEnter ? 39 : op;
        CHECK(PostMessageW(focused, 256, key, 1), 49);
    } else {
        H button = GetDlgItem(h, op);
        CHECK(button, 50);
        SendMessageW(button, Click, 0, 0);
    }
}
static inline void confirm(U api, U style, U how) {
    action = how;
    narrow = api & 1;
    alarm = SetTimer(0, 0, 80, handle);
    CHECK(alarm, 51);
    const char *text = "Save changes?", *caption = "Confirm";
    BoxArgs spec = {.size = sizeof spec,
                    .instance = owner(),
                    .text = narrow ? (const void *)text : (const void *)prompt,
                    .caption = narrow ? (const void *)caption : (const void *)title,
                    .style = style};
    int code = api == Basic      ? MessageBoxW(0, prompt, title, style)
               : api == Ansi     ? MessageBoxA(0, text, caption, style)
               : api == Ex       ? MessageBoxExW(0, prompt, title, style, 0)
               : api == ExAnsi   ? MessageBoxExA(0, text, caption, style, 0)
               : api == Indirect ? MessageBoxIndirectW(&spec)
                                 : MessageBoxIndirectA(&spec);
    CHECK(KillTimer(0, alarm), 52);
    CHECK(code && seen && phase, 53);
    note(code);
    note(phase);
    note(IsWindow(seen));
    note(GetFocus() != 0);
    done();
}
