// Compare opaque procedure identities without recording addresses. Test
// both retrieval paths and the value returned by a class update.
#include "../cswindowaa/api.h"
static Proc cls_a, cls_w, wnd_a, wnd_w;
static void identify_value(Proc p) {
    note(!!p);
    note(p == receive);
    note(p == replacement);
    note(p == cls_a);
    note(p == cls_w);
    note(p == wnd_a);
    note(p == wnd_w);
    note(p == previous);
}
static void inspect_class(H h) {
    AnsiClass a;
    Class w;
    CHECK(GetClassInfoA(owner(), aname, &a) && GetClassInfoW(owner(), wname, &w), 65);
    Proc current_a = lookup(h, 0, 1), current_w = lookup(h, 1, 1);
    identify_value(current_a);
    identify_value(current_w);
    note(current_a == a.proc);
    note(current_w == w.proc);
    note(current_a == lookup(h, 0, 1));
    note(current_w == lookup(h, 1, 1));
    note(IsWindowUnicode(h));
    note(SendMessageW(h, Detail, 41, 15));
}
static void inspect_change(U mode, int update_w, int use_get) {
    H h = make_class(mode, 0);
    current_wide = update_w;
    cls_a = lookup(h, 0, 1);
    cls_w = lookup(h, 1, 1);
    wnd_a = lookup(h, 0, 0);
    wnd_w = lookup(h, 1, 0);
    inspect_class(h);
    previous = change(h, replacement, 1);
    CHECK(previous, 66);
    identify_value(previous);
    inspect_class(h);
    Proc saved = update_w ? cls_w : cls_a;
    note(forward(previous, h, Detail, 41, 15));
    note(forward(saved, h, Detail, 41, 15));
    note(change(h, use_get ? saved : previous, 1) == replacement);
    inspect_class(h);
    shutdown(h);
}
