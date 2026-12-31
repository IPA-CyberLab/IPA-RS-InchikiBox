// Count cells and converted bytes separately. Inspect both sides of
// a full-width character and the untouched part of a short buffer.
#include "../screenarea/api.h"
API int ReadConsoleOutputCharacterA(Q, char *, D, D, D *);
API D GetConsoleOutputCP(void);
API int SetConsoleOutputCP(D);
API const W *GetCommandLineW(void);
static int option(void) {
    const W *cmd = GetCommandLineW();
    D count = 0;
    while (cmd[count])
        count++;
    static const W suffix[] = L" inchiki-utf8";
    const D n = sizeof suffix / sizeof *suffix - 1;
    if (count < n)
        return 0;
    for (D i = 0; i < n; ++i)
        if (cmd[count - n + i] != suffix[i])
            return 0;
    return 1;
}
static void read_range(Q h, int start, D capacity) {
    D n = 95;
    char a[5] = {'#', '#', '#', '#', '#'};
    W w[5] = {'#', '#', '#', '#', '#'};
    SetLastError(73);
    int ok = ReadConsoleOutputCharacterA(h, a, capacity, start, &n);
    D err = GetLastError();
    field(!!ok);
    field(err);
    field(n);
    for (int i = 0; i < 5; ++i)
        field((unsigned char)a[i]);
    n = 95;
    SetLastError(73);
    ok = ReadConsoleOutputCharacterW(h, w, capacity, start, &n);
    err = GetLastError();
    field(!!ok);
    field(err);
    field(n);
    for (int i = 0; i < 5; ++i)
        field(w[i]);
}
void start(void) {
    Q h = CreateConsoleScreenBuffer(0xc0000000u, 3, 0, 1, 0);
    if (h == ~0ull) {
        D err = GetLastError();
        append("unavailable=");
        number(err);
        finish(0);
    }
    if (option())
        CHECK(SetConsoleOutputCP(65001), 10);
    D cp = GetConsoleOutputCP();
    if (cp != 932 && cp != 65001) {
        append("page=");
        number(cp);
        CHECK(CloseHandle(h), 11);
        finish(0);
    }
    field(cp);
    D n = 0;
    CHECK(WriteConsoleOutputCharacterW(h, L"A日bC", 4, xy(0, 0), &n) && n == 4, 12);
    read_range(h, 0, 2);
    read_range(h, 0, 3);
    read_range(h, 0, 5);
    read_range(h, 1, 1);
    read_range(h, 1, 2);
    read_range(h, 2, 3);
    read_range(h, 3, 2);
    CHECK(CloseHandle(h), 13);
    finish(0);
}
