// A private, inactive screen. Never set an active screen or modify the
// reference user's terminal. Redirected output is used only for numbers.
#include "../msipkg/output.h"
typedef struct {
    W width, height, x, y, attr, left, top, right, bottom, maxwidth, maxheight;
} Info;
API D GetLastError(void);
API void SetLastError(D);
API D GetConsoleOutputCP(void);
API D GetConsoleCP(void);
API Q CreateConsoleScreenBuffer(D, D, void *, D, void *);
API D GetFileType(Q);
API int CloseHandle(Q);
API int GetConsoleMode(Q, D *);
API int SetConsoleMode(Q, D);
API int GetConsoleScreenBufferInfo(Q, Info *);
API int SetConsoleCursorPosition(Q, D);
API int SetConsoleTextAttribute(Q, W);
API int WriteConsoleW(Q, const W *, D, D *, void *);
API int WriteConsoleA(Q, const char *, D, D *, void *);
API int ReadConsoleOutputCharacterW(Q, W *, D, D, D *);
API int ReadConsoleOutputAttribute(Q, W *, D, D, D *);
static void field(const char *key, D n) {
    append(key);
    number(n);
}
static void cursor(Q h, const char *id) {
    Info i;
    CHECK(GetConsoleScreenBufferInfo(h, &i), 20);
    field(id, i.x);
    field(",", i.y);
}
void start(void) {
    D mode = 0, written = 0;
    Q output = GetStdHandle(-11);
    field("cp=", GetConsoleCP());
    field(",", GetConsoleOutputCP());
    SetLastError(73);
    D result = GetConsoleMode(output, &mode);
    field(" redirect=", result);
    field(",", GetLastError());
    if (!result) {
        SetLastError(73);
        result = WriteConsoleW(output, L"", 0, &written, 0);
        field(",", result);
        field(",", GetLastError());
    }
    Q h = CreateConsoleScreenBuffer(0xc0000000, 3, 0, 1, 0);
    if (h == ~0ull) {
        field(" unavailable=", GetLastError());
        finish(0);
    }
    Info info;
    CHECK(GetConsoleScreenBufferInfo(h, &info) && info.width >= 16 && info.height >= 3, 10);
    CHECK(GetConsoleMode(h, &mode), 11);
    field(" file=", GetFileType(h));
    field(" mode=", mode);
    CHECK(SetConsoleMode(h, 3) && SetConsoleCursorPosition(h, 0), 12);
    CHECK(SetConsoleTextAttribute(h, 0x1e), 13);
    CHECK(WriteConsoleW(h, L"ab\tC\rD", 6, &written, 0) && written == 6, 14);
    cursor(h, " cursor=");
    W data[16], attr[16];
    D n = 0;
    CHECK(ReadConsoleOutputCharacterW(h, data, 9, 0, &n) && n == 9, 15);
    CHECK(ReadConsoleOutputAttribute(h, attr, 9, 0, &n) && n == 9, 16);
    field(" row=", data[0]);
    field(",", data[1]);
    field(",", data[2]);
    field(",", data[8]);
    field(" attr=", attr[0]);
    field(",", attr[8]);
    CHECK(WriteConsoleA(h, "\nF", 2, &n, 0) && n == 2, 17);
    cursor(h, " lf=");
    CHECK(SetConsoleCursorPosition(h, (1u << 16) + info.width - 1), 18);
    CHECK(WriteConsoleW(h, L"GE", 2, &n, 0) && n == 2, 19);
    cursor(h, " wrap=");
    CHECK(SetConsoleMode(h, 1) && SetConsoleCursorPosition(h, info.width - 1), 21);
    CHECK(WriteConsoleW(h, L"HK", 2, &n, 0) && n == 2, 22);
    CHECK(ReadConsoleOutputCharacterW(h, data, 1, info.width - 1, &n) && n == 1, 23);
    field(" edge=", data[0]);
    CHECK(SetConsoleMode(h, 3) && SetConsoleCursorPosition(h, 0), 24);
    CHECK(WriteConsoleW(h, L"日本", 2, &n, 0) && n == 2, 25);
    cursor(h, " jp=");
    CHECK(ReadConsoleOutputAttribute(h, attr, 4, 0, &n) && n == 4, 26);
    field(" wide=", attr[0]);
    field(",", attr[1]);
    field(",", attr[2]);
    field(",", attr[3]);
    CHECK(CloseHandle(h), 28);
    SetLastError(73);
    result = GetConsoleMode(h, &mode);
    field(" closed=", result);
    field(",", GetLastError());
    finish(0);
}
