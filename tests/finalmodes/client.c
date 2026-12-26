#include "../finalpath/final.h"
static void reject(H h, U flags) {
    prepare();
    result[0] = '-';
    note(GetFinalPathNameByHandleW(h, result, 512, flags) == 0);
    note(GetLastError());
    note(result[0] == '-');
}
static void spelling(H h, const W *leaf, U flags) {
    prepare();
    U n = GetFinalPathNameByHandleW(h, result, 512, flags);
    note(n != 0);
    note(GetLastError());
    if (n && n < 512) {
        note(ends(result, n, leaf));
        note(ends(result, n, path));
    }
}
static char ansi[512];
static void read_ansi(H h, U flags) {
    prepare();
    U needed = GetFinalPathNameByHandleA(h, 0, 0, flags);
    note(needed > 8 && needed < 512);
    note(GetLastError());
    prepare();
    ansi[0] = '-';
    note(GetFinalPathNameByHandleA(h, ansi, 3, flags) == needed);
    note(GetLastError());
    note(ansi[0] == '-');
    prepare();
    U n = GetFinalPathNameByHandleA(h, ansi, 512, flags);
    note(n + 1 == needed);
    note(GetLastError());
    CHECK(n >= 8 && n < 512, 66);
    note(!ansi[n] && ansi[n - 1] == 't' && ansi[n - 4] == '.');
}
void start(void) {
    mounted();
    reject(0, 0);
    reject(INVALID, 0);
    reject(file, 3);
    reject(file, 5);
    reject(file, 6);
    reject(file, 7);
    reject(file, 16);
    reject(file, 0x80000000);
    const W *leaf = L"書類7.txt";
    H second = CreateFileW(leaf, 0, 7, 0, 3, 128, 0);
    CHECK(second != INVALID, 67);
    spelling(second, leaf, 0);
    spelling(second, leaf, 8);
    spelling(second, leaf, 4);
    spelling(second, leaf, 12);
    const W *target = L"after.txt";
    CHECK(MoveFileW(path, target), 68);
    spelling(file, target, 0);
    spelling(file, target, 8);
    spelling(second, target, 0);
    spelling(second, target, 8);
    read_ansi(file, 0);
    read_ansi(file, 4);
    CHECK(CloseHandle(second), 69);
    reject(second, 0);
    CHECK(MoveFileW(target, path), 70);
    finish();
}
