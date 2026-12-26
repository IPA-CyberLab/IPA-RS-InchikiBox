// Describe return sizes in relation to the length of the same resolved
// path. The working directory and volume prefixes depend on the machine.
#include "../finalpath/final.h"
static char out[1024];
static void check(H h, U flags) {
    prepare();
    U need = GetFinalPathNameByHandleA(h, 0, 0, flags);
    note(GetLastError());
    prepare();
    U n = GetFinalPathNameByHandleA(h, out, sizeof out, flags);
    note(GetLastError());
    CHECK(n > 4 && n < sizeof out && need && need <= sizeof out, 58);
    U len = 0;
    while (len < sizeof out && out[len])
        len++;
    CHECK(len < sizeof out, 59);
    note(n - len);
    note(need <= len + 4 ? need - len : need == 2 * (len + 1) ? 10 : need == 2 * len ? 11 : 99);
    note(out[len - 1]);
    for (U i = 0; i < 3; i++) {
        prepare();
        out[0] = '-';
        U r = GetFinalPathNameByHandleA(h, out, len + i, flags);
        note(r == need);
        note(r == n);
        note(GetLastError());
        note(out[0] == '-');
    }
}
void start(void) {
    mounted();
    H h = CreateFileW(L"safe.txt", 0, 7, 0, 1, 128, 0);
    CHECK(h != INVALID, 57);
    check(h, 0);
    check(h, 4);
    check(h, 1);
    check(h, 2);
    CHECK(CloseHandle(h) && DeleteFileW(L"safe.txt"), 60);
    finish();
}
