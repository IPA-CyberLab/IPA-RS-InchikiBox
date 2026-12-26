#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic);
    const W *names[] = {L"Button", L"Static", L"Edit"};
    for (U i = 0; i < 3; i++) {
        H c = ctrl(p, 10 + i, names[i], L"ラベル", 0);
        ClassEx info = {.size = sizeof info};
        H user = GetModuleHandleW(L"user32.dll");
        H modules[] = {0, owner(), user};
        for (U j = 0; j < 3; j++) {
            U v = GetClassInfoExW(modules[j], names[i], &info);
            note(v == GetClassLongW(c, -32));
            note(info.style);
            note(GetClassLongW(c, -26));
            note(info.instance == 0);
            note(info.instance == owner());
            note(info.instance == user);
            note(!!GetClassLongPtrW(c, -12));
        }
        note(GetClassLongW(c, -18));
        note(GetClassLongW(c, -20));
        note(GetClassLongPtrW(c, -16) == (Word)user);
    }
    finish_tree(p);
}
