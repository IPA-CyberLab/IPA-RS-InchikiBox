// Measure the two directions separately. The error and returned box
// on an empty intersection are visible even when no cell was copied.
#include "../screenarea/api.h"
static D point(int v, int size) {
    return v >= size - 4 ? v - size + 32 : (W)v;
}
static void transfer(Q h, Rect r, int x, int y, int w, int ht) {
    for (int put = 0; put < 2; put++) {
        Cell data[4] = {{'A', 7}, {'B', 7}, {'C', 7}, {'D', 7}};
        Rect box = r;
        SetLastError(73);
        int ok = put ? WriteConsoleOutputW(h, data, xy(2, 2), xy(x, y), &box)
                     : ReadConsoleOutputW(h, data, xy(2, 2), xy(x, y), &box);
        D err = GetLastError();
        field(!!ok);
        field(err);
        field(point(box.l, w));
        field(point(box.t, ht));
        field(point(box.r, w));
        field(point(box.b, ht));
        D mask = 0;
        for (int i = 0; i < 4; i++)
            if (data[i].c != 'A' + i)
                mask |= 1u << i;
        field(mask);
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
    Info i;
    CHECK(GetConsoleScreenBufferInfo(h, &i) && i.w >= 16 && i.h >= 8 && i.w < 32766 && i.h < 32766,
          10);
    int w = i.w, ht = i.h;
    transfer(h, (Rect){w, ht, w + 1, ht + 1}, 0, 0, w, ht);
    transfer(h, (Rect){w, 2, w + 1, 3}, 0, 0, w, ht);
    transfer(h, (Rect){2, ht, 3, ht + 1}, 0, 0, w, ht);
    transfer(h, (Rect){-2, 2, -1, 3}, 0, 0, w, ht);
    transfer(h, (Rect){0, 0, 1, 1}, 2, 0, w, ht);
    transfer(h, (Rect){-1, -1, 0, 0}, 0, 0, w, ht);
    transfer(h, (Rect){w - 1, ht - 1, w, ht}, 0, 0, w, ht);
    CHECK(CloseHandle(h), 11);
    finish(0);
}
