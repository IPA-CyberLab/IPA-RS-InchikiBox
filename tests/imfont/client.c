// Never copy system font names. Only report whether the application
// can recover its own request and when its own window is notified.
#include "api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static H root, ic;
static U changed, bad, matched, phase;
static const WideFont first = {{-23, 0, 0, 0, 700, 0, 1, 0, 1, 0, 0, 0, 0}, L"IB16"};
static const AnsiFont second = {{18, 9, 0, 0, 400, 1, 0, 1, 1, 0, 0, 0, 0}, "Test"};
static void field(U value) {
    if (pos)
        append(",");
    number(value);
}
static int same(const WideFont *w, const AnsiFont *a, U mode) {
    for (U i = 0; i < 5; ++i) {
        U want = mode == 1 ? first.name[i] : (Byte)second.name[i];
        if (w->name[i] != want || (a && (Byte)a->name[i] != want))
            return 0;
    }
    return 1;
}
static Word proc(H hwnd, U m, Word wp, Word lp) {
    if (phase && m == 0x282 && wp == 10) {
        WideFont w;
        changed++;
        bad += lp != 0 || hwnd != root;
        matched += ImmGetCompositionFontW(ic, &w) && same(&w, 0, phase);
        return 0;
    }
    return DefWindowProcW(hwnd, m, wp, lp);
}
static void attempt(U mode) {
    WideFont w;
    AnsiFont a;
    changed = bad = matched = 0;
    phase = mode;
    int ok = mode == 1 ? ImmSetCompositionFontW(ic, &first) : ImmSetCompositionFontA(ic, &second);
    field(!!ok);
    field(changed);
    U queued = 0, read = 0;
    Message m;
    while (PeekMessageW(&m, root, 0x282, 0x282, 1)) {
        CHECK(++read <= 40, 10);
        queued += m.wp == 10;
        DispatchMessageW(&m);
    }
    field(queued);
    field(changed);
    field(matched);
    field(bad);
    int wide = ImmGetCompositionFontW(ic, &w);
    int ansi = ImmGetCompositionFontA(ic, &a);
    field(!!wide);
    field(!!ansi);
    field(wide && ansi && same(&w, &a, mode));
    int height = mode == 1 ? -23 : 18;
    field(wide && ansi && w.p.height == height && a.p.height == height);
    field(wide && ansi &&
          (mode == 1 ? w.p.underline && a.p.weight == 700
                     : w.p.italic && a.p.strike && w.p.width == 9));
    phase = 0;
}
void start(void) {
    Class c = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"IBComposition"};
    CHECK(RegisterClassW(&c), 1);
    root = CreateWindowExW(0, c.name, c.name, 0x80000000, 0, 0, 144, 76, 0, 0, c.instance, 0);
    CHECK(root, 2);
    SetFocus(root);
    ic = ImmGetContext(root);
    WideFont w;
    AnsiFont a;
    field(!!ic);
    field(ic && ImmGetCompositionFontW(ic, &w));
    field(ic && ImmGetCompositionFontA(ic, &a));
    attempt(1);
    attempt(1);
    attempt(2);
    H other = ImmCreateContext();
    field(!!other);
    field(other && ImmGetCompositionFontW(other, &w));
    field(other && ImmSetCompositionFontW(other, &first));
    field(other && ImmGetCompositionFontA(other, &a) && a.p.height == -23);
    field(ic && ImmGetCompositionFontW(ic, &w) && w.p.height == 18);
    field(other && ImmDestroyContext(other));
    if (ic)
        CHECK(ImmReleaseContext(root, ic), 3);
    CHECK(DestroyWindow(root), 4);
    finish(0);
}
