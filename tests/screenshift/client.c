// Independently label each original cell. Verify character and color
// together after a move without ever changing the active console.
#include "../screenarea/api.h"
API int ScrollConsoleScreenBufferW(Q, const Rect *, const Rect *, D, const Cell *);
enum { Width = 7, Height = 4, Area = Width * Height };
static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZab";
static void move(Q h, Rect block, const Rect *clip, int x, int y) {
    Cell data[Area], fill = {'.', 0x4a};
    Rect full = {0, 0, Width - 1, Height - 1};
    for (int i = 0; i < Area; ++i)
        data[i] = (Cell){letters[i], (W)(0x10 + i)};
    CHECK(WriteConsoleOutputW(h, data, xy(Width, Height), 0, &full), 12);
    SetLastError(73);
    int ok = ScrollConsoleScreenBufferW(h, &block, clip, xy(x, y), &fill);
    D err = GetLastError();
    field(!!ok);
    field(err);
    CHECK(ReadConsoleOutputW(h, data, xy(Width, Height), 0, &full), 13);
    append(",");
    for (int i = 0; i < Area; ++i) {
        Cell c = data[i];
        int j = (int)c.a - 0x10;
        char ch = '?';
        if (c.c == fill.c && c.a == fill.a)
            ch = '.';
        else if (j >= 0 && j < Area && c.c == letters[j])
            ch = letters[j];
        char cell[] = {ch, 0};
        append(cell);
    }
}
void start(void) {
    Q h = CreateConsoleScreenBuffer(0xc0000000u, 3, 0, 1, 0);
    if (h == ~0ull) {
        D error = GetLastError();
        append("unavailable=");
        number(error);
        finish(0);
    }
    Info info;
    CHECK(GetConsoleScreenBufferInfo(h, &info) && info.w >= Width && info.h >= Height, 10);
    CHECK(SetConsoleCursorPosition(h, xy(2, 1)), 11);
    Rect all = {0, 0, Width - 1, Height - 1}, clip = {2, 1, 5, 2};
    move(h, (Rect){0, 0, 4, 1}, &all, 1, 1);
    move(h, (Rect){1, 1, 5, 3}, &all, 0, 0);
    move(h, (Rect){0, 0, 5, 3}, &clip, 1, 0);
    move(h, (Rect){1, 1, 5, 2}, &clip, 3, 2);
    move(h, (Rect){1, 0, 5, 1}, 0, 1, 2);
    move(h, (Rect){1, 0, 5, 2}, &all, -2, 1);
    CHECK(GetConsoleScreenBufferInfo(h, &info), 14);
    field(info.x);
    field(info.y);
    CHECK(CloseHandle(h), 15);
    finish(0);
}
