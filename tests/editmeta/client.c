#include "api.h"
void start(void) {
    H p = open_view(basic);
    ClassEx info = {.size = sizeof info};
    U atom = GetClassInfoExW(0, L"EDIT", &info);
    note(!!atom);
    note(info.style);
    note(info.classBytes);
    note(info.windowBytes);
    note(!!info.proc);
    note(!info.cursor);
    note(!info.icon);
    note(!info.background);
    note(!info.instance);
    H c = edit(p, 10, L"初期値", 0);
    note(atom == GetClassLongW(c, -32));
    note(GetClassLongPtrW(c, ClassProc) == (Word)info.proc);
    W name[16];
    note(GetClassNameW(c, name, 16));
    note(equal(name, L"Edit"));
    note(RealGetWindowClassW(c, name, 16));
    note(equal(name, L"Edit"));
    note(!!IsWindowUnicode(c));
    note(FindWindowExW(p, 0, L"EDIT", L"初期値") == c);
    note(!!GetClassLongPtrW(c, -16));
    snap(c);
    note(!!SetWindowTextW(c, L"試験"));
    snap(c);
    note(FindWindowExW(p, 0, L"EDIT", L"試験") == c);
    note(msg(c, 0x31, 0) == 0);
    note(msg(c, DlgCode, 0));
    note(msg(c, GetLimit, 0));
    note(msg(c, GetPassword, 0));
    finish_tree(p);
}
