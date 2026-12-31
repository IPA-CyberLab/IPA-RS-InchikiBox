// The Windows comparison uses the existing code pages without changing
// the active console. The interpreter also runs with a private option.
#include "../screenarea/api.h"
typedef unsigned char B;
API int WriteConsoleA(Q, const void *, D, D *, void *);
API int FillConsoleOutputCharacterA(Q, char, D, D, D *);
API int WriteConsoleOutputCharacterA(Q, const char *, D, D, D *);
API int ReadConsoleOutputCharacterA(Q, char *, D, D, D *);
API D GetConsoleCP(void);
API D GetConsoleOutputCP(void);
API int SetConsoleCP(D);
API int SetConsoleOutputCP(D);
API D GetACP(void);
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
static void private_pages(void) {
    CHECK(GetConsoleCP() == 932 && GetConsoleOutputCP() == 932 && GetACP() == 932, 10);
    CHECK(SetConsoleCP(65001) && GetConsoleCP() == 65001 && GetConsoleOutputCP() == 932, 11);
    CHECK(SetConsoleCP(932) && SetConsoleOutputCP(65001), 12);
    CHECK(GetConsoleCP() == 932 && GetConsoleOutputCP() == 65001 && GetACP() == 932, 13);
    CHECK(!SetConsoleOutputCP(0xffffffff) && GetLastError() == 87 && GetConsoleOutputCP() == 65001,
          14);
}
static void row(Q h, int y) {
    D pos = xy(0, y), n = 0;
    W wide[6];
    char text[12];
    for (int i = 0; i < 6; i++)
        wide[i] = 0x7d7d;
    for (int i = 0; i < 12; i++)
        text[i] = '#';
    CHECK(ReadConsoleOutputCharacterA(h, text, 12, pos, &n), 21);
    field(n);
    for (int i = 0; i < 12; i++)
        field((B)text[i]);
    CHECK(ReadConsoleOutputCharacterW(h, wide, 6, pos, &n), 22);
    field(n);
    for (int i = 0; i < 6; i++)
        field(wide[i]);
    Cell cells[6];
    Rect r = {0, y, 5, y};
    CHECK(ReadConsoleOutputW(h, cells, xy(6, 1), 0, &r), 23);
    for (int i = 0; i < 6; i++) {
        field(cells[i].c);
        field(cells[i].a & 0x300);
    }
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
        private_pages();
    D cp = GetConsoleOutputCP();
    if (cp != 932 && cp != 65001) {
        append("page=");
        number(cp);
        CHECK(CloseHandle(h), 15);
        finish(0);
    }
    // The same Japanese text (日本ｱZ) in the two supported encodings.
    static const char sjis[] = "\x93\xfa\x96\x7b\xb1Z";
    static const char utf8[] = "\xe6\x97\xa5\xe6\x9c\xac\xef\xbd\xb1Z";
    const char *text = cp == 932 ? sjis : utf8;
    D bytes = (cp == 932 ? sizeof sjis : sizeof utf8) - 1, n = 0;
    field(cp);
    CHECK(WriteConsoleA(h, text, bytes, &n, 0), 16);
    field(n);
    Info info;
    CHECK(GetConsoleScreenBufferInfo(h, &info) && info.w >= 16 && info.h >= 3, 17);
    field(info.x);
    field(info.y);
    row(h, 0);
    CHECK(FillConsoleOutputCharacterA(h, '-', 12, xy(0, 1), &n), 18);
    field(n);
    CHECK(WriteConsoleOutputCharacterA(h, text, bytes, xy(0, 1), &n), 19);
    field(n);
    row(h, 1);
    CHECK(GetConsoleScreenBufferInfo(h, &info), 20);
    field(info.x);
    field(info.y);
    CHECK(CloseHandle(h), 24);
    finish(0);
}
