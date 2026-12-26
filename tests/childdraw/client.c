#include "../childfocus/api.h"
static void fill(H h, U color) {
    H dc = GetDC(h);
    CHECK(dc, 9);
    static const Rect all = {-8, -8, 152, 90};
    H brush = CreateSolidBrush(color);
    CHECK(brush && FillRect(dc, &all, brush) && DeleteObject(brush), 10);
    CHECK(GdiFlush(), 11);
    CHECK(ReleaseDC(h, dc), 12);
}
static void pixels(H h) {
    H dc = GetDC(h);
    CHECK(dc, 13);
    note(GetPixel(dc, 0, 0));
    note(GetPixel(dc, 4, 3));
    note(GetPixel(dc, 5, 4));
    note(GetPixel(dc, 9, 7));
    note(GetPixel(dc, 10, 8));
    note(GetPixel(dc, 14, 11));
    note(GetPixel(dc, 15, 12));
    note(GetPixel(dc, 24, 18));
    note(GetPixel(dc, 45, 26));
    note(GetPixel(dc, 49, 31));
    note(GetPixel(dc, 50, 32));
    note(GetPixel(dc, 54, 35));
    note(GetPixel(dc, 55, 36));
    note(GetPixel(dc, 60, 41));
    CHECK(ReleaseDC(h, dc), 14);
}
void start(void) {
    H r = open_view(basic), a = shown(r, 10), g = shown(a, 20);
    ShowWindow(r, 8);
    reset_view(r);
    reset_view(a);
    reset_view(g);
    fill(r, 0x135724);
    fill(a, 0x356913);
    fill(g, 0x246887);
    pixels(r);
    pixels(a);
    pixels(g);
    H dc = GetDC(g);
    CHECK(dc, 15);
    note(SetPixel(dc, 5, 4, 0xabcd56));
    note(SetPixel(dc, 45, 27, 0x111122));
    note(SetPixel(dc, 44, 27, 0x222233));
    note(SetPixel(dc, 44, 28, 0x333344));
    note(GetPixel(dc, 44, 27));
    CHECK(ReleaseDC(g, dc), 16);
    pixels(r);
    finish_tree(r);
}
