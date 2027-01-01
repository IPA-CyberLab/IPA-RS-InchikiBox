// Synchronous focus changes from within a private window procedure.
// Observe callbacks and GetFocus without changing system input options.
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
static H root, left, right;
static U phase, pending, trace[64], size;
static U id(H w) {
    return !w ? 0 : w == root ? 1 : w == left ? 2 : w == right ? 3 : 4;
}
static void note(U type, H w) {
    CHECK(size < 64, 2);
    trace[size++] = phase * 1000 + type * 100 + id(w) * 10 + id(GetFocus());
}
static Word proc(H w, U m, Word wp, Word lp) {
    if (phase && (m == 7 || m == 8 || m == 0x281)) {
        U kind = m == 7 ? 1 : m == 8 ? 2 : wp ? 3 : 4;
        note(kind, w);
        if (pending == kind) {
            pending = 0;
            SetFocus(right);
            note(5, w);
        }
    }
    return DefWindowProcW(w, m, wp, lp);
}
void start(void) {
    Class cls = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"InchikiFocusRedirect"};
    CHECK(RegisterClassW(&cls), 3);
    root = CreateWindowExW(0, cls.name, L"", 0x80000000, 0, 0, 72, 32, 0, 0, cls.instance, 0);
    CHECK(root, 4);
    left = CreateWindowExW(0, cls.name, L"", 0x40000000, 0, 0, 26, 14, root, (H)1, cls.instance, 0);
    right =
        CreateWindowExW(0, cls.name, L"", 0x40000000, 30, 0, 26, 14, root, (H)2, cls.instance, 0);
    CHECK(left && right, 5);
    for (U i = 1; i <= 4; ++i) {
        SetFocus(root);
        CHECK(GetFocus() == root, 6);
        phase = pending = i;
        H previous = SetFocus(left);
        note(0, previous);
        phase = pending = 0;
    }
    CHECK(DestroyWindow(root), 7);
    number(size);
    for (U i = 0; i < size; ++i) {
        append(",");
        number(trace[i]);
    }
    finish(0);
}
