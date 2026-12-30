// Resolve the four ambiguous comparisons in ownerbox. Record categories,
// never native HWND values. Only windows created by this PE receive input.
#include "../ucrtdll/api.h"
typedef Q (*Proc)(H, D, Q, Q);
typedef struct {
    D flags;
    Proc proc;
    int cb_class, cb_window;
    H instance, icon, cursor, brush;
    const W *menu, *name;
} Class;
typedef struct {
    D style, extended;
    W count, x, y, width, height, menu, klass, title[8];
} Template;
API H GetModuleHandleW(const W *);
API void SetLastError(D);
API D GetLastError(void);
API W RegisterClassW(const Class *);
API H CreateWindowExW(D, const W *, const W *, D, int, int, int, int, H, H, H, H);
API Q DefWindowProcW(H, D, Q, Q);
API int DestroyWindow(H);
API H GetActiveWindow(void);
API H GetFocus(void);
API H SetFocus(H);
API H GetWindow(H, D);
API H GetLastActivePopup(H);
API int IsWindow(H);
API int IsWindowEnabled(H);
API Q DialogBoxIndirectParamW(H, const Template *, H, Proc, Q);
API int EndDialog(H, Q);
static H root, field, popup;
static int restore, tracking;
static D order, events;
static D target(H w) {
    if (!w)
        return 0;
    if (w == root)
        return 1;
    if (w == field)
        return 2;
    if (w == popup)
        return 3;
    if ((W)(Q)w == (W)(Q)root)
        return 4;
    return 5;
}
static void collect(void) {
    note(target(GetFocus()));
    note(target(GetActiveWindow()));
    note(target(GetLastActivePopup(root)));
    SetLastError(0x12345678);
    H enabled = GetWindow(root, 6);
    note(GetLastError());
    note(target(enabled));
    note(IsWindow(enabled) != 0);
    note(IsWindowEnabled(root) != 0);
}
static Q init(H h, D msg, Q wp, Q lp) {
    (void)wp;
    if (msg != 0x110)
        return 0;
    popup = h;
    collect();
    CHECK(EndDialog(h, lp), 9);
    return 1;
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
    if (msg == 7 && restore && field && IsWindowEnabled(h))
        SetFocus(field);
    return DefWindowProcW(h, msg, wp, lp);
}
void start(void) {
    H instance = GetModuleHandleW(0);
    Class c = {.proc = window, .instance = instance, .name = L"OwnerFocus"};
    CHECK(RegisterClassW(&c), 1);
    root = CreateWindowExW(0, c.name, L"編集", 0x10cf0000, 21, 34, 340, 166, 0, 0, instance, 0);
    CHECK(root, 2);
    field =
        CreateWindowExW(0, L"EDIT", L"確認", 0x50010080, 16, 12, 140, 28, root, (H)23, instance, 0);
    CHECK(field, 3);
    SetFocus(field);
    CHECK(GetFocus() == field, 4);
    collect();
    for (restore = 0; restore <= 1; restore++) {
        static const Template box = {
            .style = 0x80c80880, .width = 112, .height = 52, .title = L"確認"};
        SetFocus(field);
        tracking = 1;
        events = order = 0;
        note(DialogBoxIndirectParamW(instance, &box, root, init, 0x610 + restore));
        tracking = 0;
        note(events);
        note(order);
        note(!IsWindow(popup));
        collect();
    }
    CHECK(DestroyWindow(root), 5);
    finish();
}
