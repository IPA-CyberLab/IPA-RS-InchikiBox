#include "../fontfit/api.h"
// The count is not a number of glyphs. A fit must end on the last
// source byte or word belonging to a complete scalar.
static const W jp[] = L"A日本B";
static const char bytes[] = "A\x93\xfa\x96\x7b"
                            "B";
static const W pair[] = {'A', 0xd83d, 0xde00, 'B'};
static void check(H dc, int height, int half, int full) {
    int wide[6], ansi[8], fw, fa;
    int total = 2 * (half + full);
    Point w, a;
    for (int m = 0; m <= total + 1; ++m) {
        wide[4] = ansi[6] = 1111;
        CHECK(GetTextExtentExPointW(dc, jp, 4, m, &fw, wide, &w), 3);
        CHECK(GetTextExtentExPointA(dc, bytes, 6, m, &fa, ansi, &a), 4);
        CHECK(w.x == total && a.x == total && w.y == height && a.y == height, 5);
        int wc = m < half ? 0 : m < half + full ? 1 : m < half + full * 2 ? 2 : m < total ? 3 : 4;
        int bc = wc < 2 ? wc : wc == 2 ? 3 : wc == 3 ? 5 : 6;
        CHECK(fw == wc && fa == bc && wide[4] == 1111 && ansi[6] == 1111, 6);
        if (wc >= 1)
            CHECK(wide[0] == half && ansi[0] == half, 7);
        if (wc >= 2)
            CHECK(wide[1] == half + full && ansi[1] == wide[1] && ansi[2] == wide[1], 8);
        if (wc >= 3)
            CHECK(wide[2] == half + 2 * full && ansi[3] == wide[2] && ansi[4] == wide[2], 9);
        if (wc == 4)
            CHECK(wide[3] == total && ansi[5] == total, 10);
    }
    CHECK(GetTextExtentExPointW(dc, pair, 4, half + full - 1, &fw, wide, &w) && fw == 1, 11);
    CHECK(GetTextExtentExPointW(dc, pair, 4, half + full, &fw, wide, &w) && fw == 3, 12);
    CHECK(w.x == 2 * half + full && wide[1] == half + full && wide[2] == wide[1], 13);
    CHECK(GetTextExtentExPointA(dc, bytes, 6, 0, 0, ansi, &a) && ansi[5] == total, 14);
    CHECK(GetTextExtentPointW(dc, jp, 4, &w) && GetTextExtentPointA(dc, bytes, 6, &a), 15);
    CHECK(a.x == total && w.x == total && a.y == height && w.y == height, 16);
}
static void limits(H dc) {
    Point box = {35, 43};
    int fit = 47, dx[4];
    dx[0] = 614;
    CHECK(!GetTextExtentExPointA(dc, bytes, 2, 10, &fit, dx, &box) && GetLastError() == 1113, 21);
    CHECK(!GetTextExtentExPointW(dc, pair, 2, 10, &fit, dx, &box) && GetLastError() == 1113, 22);
    CHECK(!GetTextExtentExPointW(dc, jp, -1, 10, &fit, dx, &box) && GetLastError() == 87, 23);
    CHECK(!GetTextExtentExPointA(dc, 0, 1, 10, &fit, dx, &box) && GetLastError() == 87, 24);
    CHECK(!GetTextExtentExPointA(dc, bytes, 1, 10, &fit, dx, 0) && GetLastError() == 87, 25);
    CHECK(!GetTextExtentExPointW(dc, jp, 257, 10, &fit, dx, &box) && GetLastError() == 87, 26);
    CHECK(box.x == 35 && box.y == 43 && dx[0] == 614 && fit == 47, 27);
    static char long_line[512];
    static int ends[513];
    for (U i = 0; i < 512; ++i)
        long_line[i] = (i & 1) ? (char)0xfa : (char)0x93;
    ends[512] = 713;
    CHECK(GetTextExtentExPointA(dc, long_line, 512, 4095, &fit, ends, &box), 28);
    CHECK(box.x == 4096 && box.y == 16 && fit == 510 && ends[509] == 4080 && ends[512] == 713, 29);
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 1);
    limits(dc);
    check(dc, 16, 8, 16);
    H odd = CreateFontW(-17, 0, 0, 0, 700, 1, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    H original = SelectObject(dc, odd);
    CHECK(odd && original, 2);
    check(dc, 17, 9, 17);
    H stretch = CreateFontW(64, 13, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, L"IB16");
    CHECK(stretch && SelectObject(dc, stretch) == odd && DeleteObject(odd), 17);
    check(dc, 64, 13, 26);
    CHECK(SelectObject(dc, original) == stretch && DeleteObject(stretch) && DeleteDC(dc), 18);
    ExitProcess(0);
}
