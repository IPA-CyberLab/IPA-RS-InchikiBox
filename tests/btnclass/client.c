#include "api.h"
static void probe(H root, const W *name, const W *canon, U id) {
    ClassEx info = {.size = sizeof info};
    note(!!GetClassInfoExW(0, name, &info));
    note(info.style);
    note(info.classBytes);
    note(info.windowBytes);
    note(!!info.proc);
    note(!info.instance);
    note(info.instance == owner());
    note(!info.icon);
    note(!info.cursor);
    note(!info.background);
    note(!info.menu);
    note(info.name == name);
    Class tmp = {0};
    note(!!GetClassInfoW(owner(), name, &tmp));
    note(tmp.proc == info.proc);
    note(tmp.instance == info.instance);
    H c = ctrl(root, id, name, L"こんにちは", 0);
    note(GetWindowLongPtrW(c, Instance) == (Word)owner());
    note(GetClassLongPtrW(c, -16) == (Word)info.instance);
    note(GetWindowLongPtrW(c, WindowProc) == (Word)info.proc);
    note(GetClassLongPtrW(c, ClassProc) == (Word)info.proc);
    note(GetClassLongW(c, -26) != 0);
    note(!!IsWindowUnicode(c));
    W text[32];
    note(GetClassNameW(c, text, 32));
    note(equal(text, canon));
    note(RealGetWindowClassW(c, text, 32));
    note(equal(text, canon));
    note(style(c));
    note(GetWindowLongW(c, -20));
    note(FindWindowExW(root, 0, canon, L"こんにちは") == c);
    note(FindWindowExW(root, 0, ATOM(GetClassLongW(c, -32)), 0) == c);
    note(msg(c, DlgCode, 0));
    note(GetWindowTextW(c, text, 32));
    note(equal(text, L"こんにちは"));
}
void start(void) {
    H p = open_view(basic);
    probe(p, L"bUtToN", L"Button", 10);
    probe(p, L"STATIC", L"Static", 20);
    finish_tree(p);
}
