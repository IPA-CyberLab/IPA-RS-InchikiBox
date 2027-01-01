// Destroy one of our two child windows while a synchronous focus
// notification is in progress. Never act on a foreign window.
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
#include "../msipkg/report.h"
static H root, old_child, next_child;
static U phase, pending, trace[72], used;
static U id(H h) {
    return !h ? 0 : h == root ? 1 : h == old_child ? 2 : h == next_child ? 3 : 4;
}
static void note(U kind, H h) {
    CHECK(used < sizeof(trace) / sizeof(*trace), 2);
    trace[used++] = 1000 * phase + 100 * kind + 10 * id(h) + id(GetFocus());
}
static Word proc(H w, U m, Word wp, Word lp) {
    if (phase && (m == 7 || m == 8 || m == 0x281)) {
        U kind = m == 7 ? 1 : m == 8 ? 2 : wp ? 3 : 4;
        note(kind, w);
        if (pending == kind) {
            pending = 0;
            H close = phase == 2 ? old_child : next_child;
            CHECK(DestroyWindow(close), 3);
            note(5, close);
            if (close == w)
                return 0;
        }
    }
    return DefWindowProcW(w, m, wp, lp);
}
void start(void) {
    Class cls = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"IBFocusLifetime"};
    CHECK(RegisterClassW(&cls), 4);
    for (U i = 1; i <= 4; ++i) {
        root = CreateWindowExW(0, cls.name, L"", 0x80000000, 0, 0, 72, 32, 0, 0, cls.instance, 0);
        CHECK(root, 5);
        old_child = CreateWindowExW(0, cls.name, L"", 0x40000000, 0, 0, 26, 14, root, (H)1,
                                    cls.instance, 0);
        next_child = CreateWindowExW(0, cls.name, L"", 0x40000000, 30, 0, 26, 14, root, (H)2,
                                     cls.instance, 0);
        CHECK(old_child && next_child, 6);
        SetFocus(old_child);
        CHECK(GetFocus() == old_child, 7);
        phase = pending = i;
        H previous = SetFocus(next_child);
        note(0, previous);
        phase = pending = 0;
        CHECK(DestroyWindow(root), 8);
    }
    number(used);
    for (U i = 0; i < used; ++i) {
        append(",");
        number(trace[i]);
    }
    finish(0);
}
