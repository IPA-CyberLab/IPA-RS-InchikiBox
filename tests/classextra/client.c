#include "../classes/api.h"
#define READ(call)                                                                                 \
    do {                                                                                           \
        SetLastError(MARK);                                                                        \
        Word n = (call);                                                                           \
        both(n);                                                                                   \
        note(GetLastError());                                                                      \
    } while (0)
void start(void) {
    static const W name[] = L"Inchiki共有";
    W id = setup(name, basic, 15, 8);
    H h = make(name);
    CHECK(h, 2);
    OBS(GetClassLongW(h, -18));
    OBS(GetClassLongW(h, -20));
    OBS(GetClassLongW(h, -26));
    OBS(GetClassLongW(h, -32) == id);
    OBS(GetClassLongPtrW(h, -32) == id);
    OBS(GetClassLongPtrW(h, ClassProc) == (Word)basic);
    OBS(GetClassLongPtrW(h, -16) == (Word)owner());
    OBS(GetClassLongPtrW(h, -8) == 0);
    OBS(GetClassLongPtrW(h, -10) == 0);
    OBS(GetClassLongPtrW(h, -12) == 0);
    OBS(GetClassLongPtrW(h, -14) == 0);
    OBS(GetClassLongPtrW(h, -34) == 0);
    OBS(GetClassLongW(h, -5));
    READ(GetClassLongPtrW(h, 0));
    READ(SetClassLongPtrW(h, 0, 0x89abcdef01234567ull));
    OBS(GetClassLongW(h, 0));
    OBS(GetClassLongW(h, 4));
    OBS(GetClassLongW(h, 1));
    OBS(SetClassLongW(h, 3, 0x12345678));
    READ(GetClassLongPtrW(h, 0));
    READ(SetClassLongPtrW(h, 7, 0x1234ffff00000abcull));
    READ(GetClassLongPtrW(h, 7));
    READ(GetClassLongPtrW(h, 8));
    OBS(GetClassLongW(h, 11));
    OBS(GetClassLongW(h, 12));
    OBS(SetClassLongW(h, 12, 5));
    READ(SetClassLongPtrW(h, 8, 6));
    READ(GetWindowLongPtrW(h, 0));
    CHECK(DestroyWindow(h), 3);
    h = make(ATOM(id));
    CHECK(h, 4);
    READ(GetClassLongPtrW(h, 0));
    READ(GetClassLongPtrW(h, 7));
    CHECK(DestroyWindow(h) && UnregisterClassW(name, owner()), 5);
    id = setup(name, basic, 15, 8);
    h = make(ATOM(id));
    CHECK(h, 6);
    READ(GetClassLongPtrW(h, 0));
    READ(GetClassLongPtrW(h, 7));
    CHECK(DestroyWindow(h), 7);
    done();
}
