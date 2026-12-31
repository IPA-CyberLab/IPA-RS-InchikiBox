// Only an inactive screen belonging to this test. Compare inclusive
// clipping, the input array's stride, cursor state and independent planes.
#include "api.h"
static void rectangle(Rect r, int x, int y) {
    field((W)(r.l - x));
    field((W)(r.t - y));
    field((W)(r.r - x));
    field((W)(r.b - y));
}
static void cursor(Q h) {
    Cursor c = {37, 0};
    CHECK(SetConsoleCursorInfo(h, &c), 12);
    c.size = 0;
    c.visible = 1;
    CHECK(GetConsoleCursorInfo(h, &c), 13);
    field(c.size);
    field(!!c.visible);
    c.size = 101;
    SetLastError(73);
    int ok = SetConsoleCursorInfo(h, &c);
    D err = GetLastError();
    field(!!ok);
    field(err);
    c.size = 0;
    CHECK(GetConsoleCursorInfo(h, &c), 14);
    field(c.size);
    c.size = 100;
    c.visible = 1;
    CHECK(SetConsoleCursorInfo(h, &c) && GetConsoleCursorInfo(h, &c), 15);
    field(c.size);
    field(!!c.visible);
}
static void regions(Q h, int w, int ht) {
    Cell src[15], outbuf[20];
    for (int i = 0; i < 15; i++)
        src[i] = (Cell){(W)('A' + i), (W)(i + 16)};
    for (int i = 0; i < 20; i++)
        outbuf[i] = (Cell){'#', 97};
    Rect r = {3, 1, 9, 3};
    CHECK(WriteConsoleOutputW(h, src, xy(5, 3), xy(2, 1), &r), 16);
    rectangle(r, 0, 0);
    r = (Rect){3, 1, 5, 2};
    CHECK(ReadConsoleOutputW(h, outbuf, xy(5, 4), xy(1, 1), &r), 17);
    rectangle(r, 0, 0);
    for (int i = 5; i < 15; i++) {
        field(outbuf[i].c);
        field(outbuf[i].a);
    }
    r = (Rect){w - 2, ht - 1, w + 1, ht};
    CHECK(WriteConsoleOutputW(h, src, xy(5, 3), xy(1, 0), &r), 18);
    rectangle(r, w - 2, ht - 1);
    r = (Rect){w - 2, ht - 1, w + 1, ht};
    CHECK(ReadConsoleOutputW(h, outbuf, xy(5, 4), xy(0, 0), &r), 19);
    rectangle(r, w - 2, ht - 1);
    field(outbuf[0].c);
    field(outbuf[1].c);
    field(outbuf[2].c);
    r = (Rect){w, ht, w + 1, ht + 1};
    int ok = ReadConsoleOutputW(h, outbuf, xy(5, 4), xy(0, 0), &r);
    field(!!ok);
    field(r.r < r.l && r.b < r.t);
    field(outbuf[0].c);
}
static void linear(Q h, int w, int ht) {
    D start = xy(w - 2, 0), n = 0;
    W attrs[] = {30, 31, 32}, chars[6], colors[6];
    CHECK(FillConsoleOutputAttribute(h, 27, 6, start, &n), 20);
    field(n);
    CHECK(FillConsoleOutputCharacterW(h, '-', 6, start, &n), 21);
    field(n);
    CHECK(WriteConsoleOutputCharacterW(h, L"abc", 3, xy(w - 1, 0), &n), 22);
    field(n);
    CHECK(WriteConsoleOutputAttribute(h, attrs, 3, xy(0, 1), &n), 23);
    field(n);
    CHECK(ReadConsoleOutputCharacterW(h, chars, 6, start, &n) && n == 6, 24);
    CHECK(ReadConsoleOutputAttribute(h, colors, 6, start, &n) && n == 6, 25);
    for (int i = 0; i < 6; i++) {
        field(chars[i]);
        field(colors[i]);
    }
    CHECK(FillConsoleOutputAttribute(h, 29, 9, xy(w - 2, ht - 1), &n), 26);
    field(n);
    CHECK(WriteConsoleOutputCharacterW(h, L"XY", 2, xy(w - 1, ht - 1), &n), 27);
    field(n);
    CHECK(WriteConsoleOutputCharacterW(h, L"日本", 2, xy(7, 2), &n), 28);
    field(n);
    CHECK(ReadConsoleOutputAttribute(h, colors, 4, xy(7, 2), &n) && n == 4, 29);
    for (D i = 0; i < 4; i++)
        field(colors[i] & 0x300);
}
void start(void) {
    Q h = CreateConsoleScreenBuffer(0xc0000000u, 3, 0, 1, 0);
    if (h == ~0ull) {
        D error = GetLastError();
        append("unavailable=");
        number(error);
        finish(0);
    }
    Info i;
    CHECK(GetConsoleScreenBufferInfo(h, &i) && i.w >= 16 && i.h >= 4 && i.w < 32766 && i.h < 32766,
          10);
    CHECK(SetConsoleCursorPosition(h, xy(2, 1)), 11);
    cursor(h);
    regions(h, i.w, i.h);
    linear(h, i.w, i.h);
    CHECK(GetConsoleScreenBufferInfo(h, &i), 30);
    field(i.x);
    field(i.y);
    CHECK(CloseHandle(h), 31);
    finish(0);
}
