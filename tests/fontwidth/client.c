// The loader supplies no libraries or CRT. Compare integral IB16 widths
// and exact IEEE-754 encodings using integers only.
#include "../fontfit/api.h"
static void family(H dc, int narrow, int full, U fhalf, U fwide) {
    int x[5];
    U y[4];
    x[0] = 113;
    x[4] = 117;
    CHECK(GetCharWidthW(dc, 'A', 'C', x + 1) && x[1] == narrow && x[2] == narrow && x[3] == narrow,
          3);
    CHECK(x[0] == 113 && x[4] == 117, 4);
    CHECK(GetCharWidth32A(dc, 'A', 'C', x + 1) && x[1] == narrow && x[2] == narrow &&
              x[3] == narrow,
          5);
    CHECK(GetCharWidthA(dc, 0x93fa, 0x93fa, x) && x[0] == full, 6);
    CHECK(GetCharWidth32W(dc, 0x65e5, 0x65e5, x) && x[0] == full, 7);
    CHECK(GetCharWidth32W(dc, 0x672c, 0x672c, x) && x[0] == full, 8);
    CHECK(GetCharWidth32W(dc, 0xffff, 0xffff, x) && x[0] == narrow, 9);
    y[3] = 602;
    CHECK(GetCharWidthFloatA(dc, 'A', 'C', y) && y[0] == fhalf && y[2] == fhalf && y[3] == 602, 10);
    CHECK(GetCharWidthFloatW(dc, 0x65e5, 0x65e5, y) && y[0] == fwide && y[1] == fhalf, 11);
}
static void invalid(H dc) {
    U flags[7];
    for (U i = 0; i < 7; i++)
        flags[i] = 374;
    CHECK(GetTextCharset(dc) == 128 && GetTextCharsetInfo(dc, flags, 0) == 128 && flags[6] == 374,
          12);
    for (U i = 0; i < 6; i++)
        CHECK(flags[i] == 0, 13);
    flags[0] = 813;
    CHECK(GetTextCharsetInfo(dc, flags, 1) == 1 && flags[0] == 813 && GetLastError() == 87, 14);
    CHECK(GetTextCharset(0) == 1 && GetLastError() == 6, 15);
    int x[257];
    x[0] = 551;
    CHECK(!GetCharWidthW(dc, 6, 5, x) && GetLastError() == 87, 16);
    CHECK(!GetCharWidthW(dc, 0, 256, x) && GetLastError() == 50, 17);
    CHECK(!GetCharWidth32A(dc, 0x817e, 0x817f, x) && GetLastError() == 1113, 18);
    CHECK(!GetCharWidth32W(dc, 65536, 65536, x) && GetLastError() == 87, 19);
    CHECK(!GetCharWidthFloatW(dc, 65, 65, 0) && GetLastError() == 87 && x[0] == 551, 20);
    x[256] = 552;
    CHECK(GetCharWidth32A(dc, 0, 255, x) && x[65] == 8 && x[256] == 552, 21);
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 1);
    family(dc, 8, 16, 0x41000000, 0x41800000);
    invalid(dc);
    static const U sizes[3] = {1, 17, 64};
    static const U half[3] = {0x3f800000, 0x41100000, 0x42000000};
    static const U full[3] = {0x3f800000, 0x41880000, 0x42800000};
    for (U i = 0; i < 3; ++i) {
        H f = CreateFontW(sizes[i], 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
        H old = SelectObject(dc, f);
        CHECK(f && old, 2);
        family(dc, (sizes[i] + 1) / 2, sizes[i], half[i], full[i]);
        CHECK(SelectObject(dc, old) == f && DeleteObject(f), 22);
    }
    CHECK(DeleteDC(dc), 23);
    ExitProcess(0);
}
