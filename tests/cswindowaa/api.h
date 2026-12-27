// Saved procedure values are opaque. Compare their identities, call
// only the values returned by the published APIs and restore each one
// through the entry point that returned it.
#include "../cabase/api.h"
enum { AsClass = 1, ViaWide = 2, Short = 4, FetchOnly = 8 };
static int current_wide;
static Proc previous;
static Word forward(Proc p, H h, U m, Word w, Word l) {
    return current_wide ? CallWindowProcW(p, h, m, w, l) : CallWindowProcA(p, h, m, w, l);
}
static Word replacement(H h, U m, Word w, Word l) {
    if (m == Detail)
        return forward(previous, h, m, w, l) + 101;
    if (m == OnSet && l) {
        const unsigned char *s = (const unsigned char *)l;
        note(s[0]);
        note(s[1]);
    }
    return forward(previous, h, m, w, l);
}
static Proc lookup(H h, int wide, int cls) {
    if (cls)
        return (Proc)(wide ? GetClassLongPtrW(h, ClassProc) : GetClassLongPtrA(h, ClassProc));
    return (Proc)(wide ? GetWindowLongPtrW(h, WindowProc) : GetWindowLongPtrA(h, WindowProc));
}
static Proc change(H h, Proc incoming, int cls) {
    if (cls)
        return (Proc)(current_wide ? SetClassLongPtrW(h, ClassProc, (Word)incoming)
                                   : SetClassLongPtrA(h, ClassProc, (Word)incoming));
    return (Proc)(current_wide ? SetWindowLongPtrW(h, WindowProc, (Word)incoming)
                               : SetWindowLongPtrA(h, WindowProc, (Word)incoming));
}
static void describe(H h, int cls) {
    note(IsWindowUnicode(h));
    Proc a = lookup(h, 0, cls);
    Proc b = lookup(h, 1, cls);
    note(!!a);
    note(!!b);
    note(a == b);
    note(a == receive);
    note(b == receive);
    note(a == replacement);
    note(b == replacement);
    note(a == lookup(h, 0, cls));
    note(b == lookup(h, 1, cls));
}
static inline void probe_change(U mode, U options) {
    H h = make_class(mode, 0);
    int cls = !!(options & AsClass);
    current_wide = !!(options & ViaWide);
    describe(h, cls);
    Proc before = lookup(h, current_wide, cls);
    CHECK(before, 41);
    if (options & FetchOnly)
        previous = before;
    else {
        SetLastError(MARK);
        previous = change(h, replacement, cls);
        U error = GetLastError();
        CHECK(previous, 42);
        note(error);
    }
    note(previous == receive);
    note(previous == before);
    describe(h, cls);
    note(forward(previous, h, Detail, 4, 13));
    note(SendMessageA(h, Detail, 4, 13));
    note(SendMessageW(h, Detail, 4, 13));
    tracing = 1;
    static const char narrow[16] = "Cell";
    static const W wide[16] = L"Cell";
    Word p = current_wide ? (Word)wide : (Word)narrow;
    OBS(forward(previous, h, OnSet, 0, p));
    OBS(forward(previous, h, OnCount, 0, 0));
    W out[12];
    for (int i = 0; i < 12; i++)
        out[i] = 0x2323;
    OBS(forward(previous, h, OnRead, options & Short ? 3 : 8, (Word)out));
    for (int i = 0; i < 10; i++)
        note(((unsigned char *)out)[i]);
    if (!(options & FetchOnly)) {
        OBS(SetWindowTextA(h, narrow));
        OBS(SetWindowTextW(h, wide));
        tracing = 0;
        Proc changed = change(h, previous, cls);
        CHECK(changed, 43);
        note(changed == replacement);
        note(lookup(h, current_wide, cls) == before);
        note(lookup(h, !ansi, cls) == receive);
        note(IsWindowUnicode(h));
        note(SendMessageW(h, Detail, 4, 13));
    }
    tracing = 0;
    shutdown(h);
}
