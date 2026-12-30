// Exercise an owned dialog inside our own window procedure. In unattended
// runs only a thread timer in this PE can press a button on our dialog.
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
_Static_assert(sizeof(Class) == 72 && __builtin_offsetof(Template, title) == 22, "Win64 layout");
API const W *GetCommandLineW(void);
API H GetModuleHandleW(const W *);
API W RegisterClassW(const Class *);
API H CreateWindowExW(D, const W *, const W *, D, int, int, int, int, H, H, H, H);
API Q DefWindowProcW(H, D, Q, Q);
API int DestroyWindow(H);
API int UpdateWindow(H);
API H GetActiveWindow(void);
API H GetFocus(void);
API H SetFocus(H);
API H GetDlgItem(H, int);
API H GetWindow(H, D);
API H GetParent(H);
API H GetAncestor(H, D);
API H GetLastActivePopup(H);
API Q GetWindowLongPtrW(H, int);
API int GetWindowTextW(H, W *, int);
API int IsWindow(H);
API int IsWindowEnabled(H);
API int IsWindowVisible(H);
API int PostMessageW(H, D, Q, Q);
API Q SendMessageW(H, D, Q, Q);
API Q SetTimer(H, Q, D, void (*)(H, D, Q, D));
API int KillTimer(H, Q);
API int MessageBoxW(H, const W *, const W *, D);
API Q DialogBoxIndirectParamW(H, const Template *, H, Proc, Q);
API int EndDialog(H, Q);

static H main_window, field, instance, popup;
static D cancel, disabled, enabled, order, attempts;
static Q timer;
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
static void observe(H h) {
    note(IsWindow(main_window) != 0);
    note(IsWindowVisible(main_window) != 0);
    note(IsWindowEnabled(main_window) != 0);
    note(IsWindow(field) != 0);
    note(named(main_window, title));
    note(GetParent(h) == main_window);
    note(GetWindow(h, 4) == main_window);
    note(GetWindow(main_window, 4) == 0);
    note(GetWindowLongPtrW(h, -8) == (Q)main_window);
    note(GetAncestor(h, 2) == h);
    note(GetAncestor(h, 3) == main_window);
}
static void drive(H h, D msg, Q id, D tick) {
    (void)tick;
    CHECK(!h && msg == 0x113 && id == timer && ++attempts < 40, 20);
    H d = GetActiveWindow();
    if (!d || d == main_window || !IsWindowVisible(d) || !GetFocus() || !named(d, ask))
        return;
    H yes = GetDlgItem(d, 6);
    CHECK(yes && GetParent(yes) == d && KillTimer(0, id), 21);
    timer = 0;
    popup = d;
    observe(d);
    note(GetWindow(main_window, 6) == d);
    note(GetLastActivePopup(main_window) == d);
    note(GetAncestor(yes, 2) == d);
    note(GetAncestor(yes, 3) == main_window);
    note(GetFocus() == yes);
    CHECK(PostMessageW(d, 0x111, 6, (Q)yes), 22);
}
static Q init(H h, D msg, Q wp, Q lp) {
    (void)wp;
    if (msg != 0x110)
        return 0;
    popup = h;
    note(lp == 0x1213444455556666ull);
    observe(h);
    CHECK(EndDialog(h, 0x123456789abcdef0ull), 23);
    return 1;
}
static Q window(H h, D msg, Q wp, Q lp) {
    if (msg == 0x1f) {
        cancel++;
        order = order * 10 + 1;
    }
    if (msg == 10) {
        if (wp)
            enabled++;
        else
            disabled++;
        order = order * 10 + (wp ? 3 : 2);
    }
    if (msg == 0x111 && wp == 100)
        return MessageBoxW(h, message, ask, 0x24);
    if (msg == 0x111 && wp == 101) {
        static const Template box = {
            .style = 0x80c80880, .width = 112, .height = 52, .title = L"確認"};
        return DialogBoxIndirectParamW(instance, &box, h, init, 0x1213444455556666ull);
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void restored(void) {
    note(cancel);
    note(disabled);
    note(enabled);
    note(order);
    note(IsWindow(popup) != 0);
    note(IsWindowEnabled(main_window) != 0);
    note(GetActiveWindow() == main_window);
    note(GetFocus() == field);
    note(GetLastActivePopup(main_window) == main_window);
    note(GetWindow(main_window, 6) == main_window);
    note(GetDlgItem(main_window, 21) == field);
    note(named(field, text));
    cancel = disabled = enabled = order = 0;
}
void start(void) {
    const W *p = GetCommandLineW();
    while (*p)
        p++;
    int manual = p != GetCommandLineW() && p[-1] == '!';
    instance = GetModuleHandleW(0);
    Class c = {.proc = window, .instance = instance, .brush = (H)16, .name = L"OwnedBox"};
    CHECK(RegisterClassW(&c), 1);
    main_window = CreateWindowExW(0, c.name, title, 0x10cf0000, 54, 42, 530, 226, 0, 0, instance, 0);
    CHECK(main_window, 2);
    field = CreateWindowExW(0, L"EDIT", text, 0x50810080, 24, 22, 318, 30, main_window, (H)21,
                            instance, 0);
    CHECK(field, 3);
    SetFocus(field);
    UpdateWindow(main_window);
    UpdateWindow(field);
    CHECK(GetFocus() == field, 4);
    if (!manual) {
        timer = SetTimer(0, 0, 60, drive);
        CHECK(timer, 5);
    }
    Q choice = SendMessageW(main_window, 0x111, 100, 0);
    if (manual) {
        CHECK(choice == 6 || choice == 7, 6);
        CHECK(IsWindowEnabled(main_window) && GetFocus() == field && named(field, text), 7);
        DestroyWindow(main_window);
        ExitProcess(choice);
    }
    CHECK(!timer, 8);
    note(choice);
    restored();
    Q result = SendMessageW(main_window, 0x111, 101, 0);
    note(result);
    note(result >> 32);
    restored();
    note(DestroyWindow(main_window) != 0);
    note(IsWindow(field) != 0);
    finish();
}
