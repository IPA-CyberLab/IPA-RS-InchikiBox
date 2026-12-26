#include "../btnclass/api.h"
static void test(H root, const W *name) {
    H h = ctrl(root, 10, name, L"例", 0);
    H instance = (H)GetClassLongPtrW(h, -16);
    H user = GetModuleHandleW(L"user32.dll");
    note(!!user);
    note(instance == owner());
    note(instance == user);
    note(!instance);
    ClassEx info = {.size = sizeof info};
    H modules[] = {0, owner(), user};
    for (unsigned i = 0; i < 3; i++) {
        U atom = GetClassInfoExW(modules[i], name, &info);
        note(atom == GetClassLongW(h, -32));
        note(info.instance == modules[i]);
        note(info.instance == instance);
        note(info.instance == owner());
        note((Word)info.cursor == GetClassLongPtrW(h, -12));
        note(!!info.cursor);
        note(!info.background);
        note(info.style == GetClassLongW(h, -26));
        note(info.windowBytes == (int)GetClassLongW(h, -18));
    }
    W text[20];
    note(GetClassNameW(h, text, 20));
    note(text[0]);
    note(text[1]);
    note(text[2]);
    note(msg(h, 0x31, 0) == 0);
    note(!!DestroyWindow(h));
}
void start(void) {
    H p = open_view(basic);
    test(p, L"BUTTON");
    test(p, L"static");
    finish_tree(p);
}
