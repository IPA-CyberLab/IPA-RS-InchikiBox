#include "../classes/api.h"
#define READ(call)                                                                                 \
    do {                                                                                           \
        SetLastError(MARK);                                                                        \
        Word n = (call);                                                                           \
        both(n);                                                                                   \
        note(GetLastError());                                                                      \
    } while (0)
void start(void) {
    const W *name = L"Inchiki個別";
    W id = setup(name, basic, 8, 15);
    H h = make(name);
    CHECK(h, 2);
    OBS(GetWindowLongPtrW(h, WindowProc) == (Word)basic);
    OBS(GetWindowLongPtrW(h, Instance) == (Word)owner());
    OBS(GetWindowLongW(h, -7));
    READ(GetWindowLongPtrW(h, 0));
    READ(SetWindowLongPtrW(h, 0, 0x89abcdef01234567ull));
    OBS(GetWindowLongW(h, 0));
    OBS(GetWindowLongW(h, 4));
    OBS(GetWindowLongW(h, 1));
    OBS(SetWindowLongW(h, 3, 0x12345678));
    READ(GetWindowLongPtrW(h, 0));
    READ(SetWindowLongPtrW(h, 7, 0x1234ffff00000abcull));
    READ(GetWindowLongPtrW(h, 7));
    READ(GetWindowLongPtrW(h, 8));
    OBS(GetWindowLongW(h, 11));
    OBS(GetWindowLongW(h, 12));
    OBS(SetWindowLongW(h, 12, 5));
    READ(SetWindowLongPtrW(h, 8, 6));
    READ(GetClassLongPtrW(h, 0));
    READ(SetWindowLongPtrW(h, User, 0x1234123488881111ull));
    OBS(SetWindowLongW(h, User, (int)0xffeeddcc));
    READ(GetWindowLongPtrW(h, User));
    OBS(GetWindowLongW(h, User));
    OBS(SetWindowLongW(h, User, 0x10203040));
    READ(GetWindowLongPtrW(h, User));
    CHECK(DestroyWindow(h), 3);
    OBS(GetWindowLongW(h, 0));
    READ(SetWindowLongPtrW(h, 0, 8));
    h = make(ATOM(id));
    CHECK(h, 4);
    READ(GetWindowLongPtrW(h, 0));
    READ(GetWindowLongPtrW(h, 7));
    READ(GetWindowLongPtrW(h, User));
    CHECK(DestroyWindow(h), 5);
    done();
}
