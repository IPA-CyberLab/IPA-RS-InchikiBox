// Observe focus and IME messages for this process's hidden windows.
// No keyboard input, host keyboard layout change or persistent settings.
#include "../editor/windows.h"
typedef U D;
typedef H Q;
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API H GetFocus(void);
API H SetFocus(H);
API H ImmAssociateContext(H, H);
#include "../msipkg/report.h"
static H root, a, b;
static U active, inactive, flags, stage, events[64], count;
static U name(H w) {
    return !w ? 0 : w == root ? 1 : w == a ? 2 : w == b ? 3 : 4;
}
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static Word client(H w, U m, Word wp, Word lp) {
    if (stage && (m == 7 || m == 8 || m == 0x281)) {
        U kind = m == 7 ? 1 : m == 8 ? 2 : wp ? 3 : 4;
        if (kind == 3)
            active++;
        if (kind == 4)
            inactive++;
        if (m == 0x281)
            flags |= (U)lp;
        CHECK(count < 64, 4);
        events[count++] = stage * 1000 + kind * 100 + name(w) * 10 + name(GetFocus());
    }
    return DefWindowProcW(w, m, wp, lp);
}
static void focus(H w, U step) {
    stage = step;
    SetFocus(w);
    CHECK(count < 64, 5);
    events[count++] = step * 1000 + name(GetFocus());
}
void start(void) {
    Class cls = {0, client, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"InchikiFocusTrace"};
    CHECK(RegisterClassW(&cls), 2);
    root = CreateWindowExW(0, cls.name, L"", 0x80000000, 0, 0, 72, 32, 0, 0, cls.instance, 0);
    CHECK(root, 3);
    a = CreateWindowExW(0, cls.name, L"", 0x40000000, 0, 0, 26, 14, root, (H)1, cls.instance, 0);
    b = CreateWindowExW(0, cls.name, L"", 0x40000000, 30, 0, 26, 14, root, (H)2, cls.instance, 0);
    CHECK(a && b, 6);
    focus(root, 1);
    focus(a, 2);
    focus(a, 3);
    focus(b, 4);
    H old = ImmAssociateContext(a, 0);
    focus(a, 5);
    focus(0, 6);
    stage = 0;
    ImmAssociateContext(a, old);
    CHECK(DestroyWindow(root), 7);
    field(active);
    field(inactive);
    field(flags);
    field(count);
    for (U i = 0; i < count; i++)
        field(events[i]);
    finish(0);
}
