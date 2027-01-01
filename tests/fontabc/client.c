// The host checks all three integer and binary32 fields against an independent reading
// of the bitmap data, including the Japanese full-width glyphs.
#include "api.h"
static Width values[258];
typedef int (*Measure)(H, U, U, Width *);
static void inspect(H dc, Measure narrow, Measure wide) {
    values[0].after = 181;
    values[96].before = 182;
    CHECK(wide(dc, 32, 126, values + 1), 10);
    CHECK(values[0].after == 181 && values[96].before == 182, 11);
    Width ansi[3];
    CHECK(narrow(dc, 'A', 'C', ansi), 12);
    for (U i = 0; i < 3; i++) {
        Width a = values[34 + i];
        CHECK(ansi[i].before == a.before && ansi[i].black == a.black && ansi[i].after == a.after,
              13);
    }
    CHECK(wide(dc, 0x65e5, 0x65e5, values + 96), 14);
    CHECK(wide(dc, 0x672c, 0x672c, values + 97), 15);
    CHECK(narrow(dc, 0x93fa, 0x93fa, ansi), 16);
    CHECK(ansi[0].before == values[96].before && ansi[0].black == values[96].black &&
              ansi[0].after == values[96].after,
          17);
    CHECK(wide(dc, 0x378, 0x378, values + 98), 18);
    CHECK(values[98].before == values[32].before && values[98].black == values[32].black &&
              values[98].after == values[32].after,
          19);
    U wrote;
    CHECK(WriteFile(GetStdHandle(-11), values + 1, 98 * sizeof(Width), &wrote, 0) &&
              wrote == 98 * sizeof(Width),
          20);
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 1);
    values[0].before = 13;
    CHECK(!GetCharABCWidthsFloatW(dc, 5, 4, values) && GetLastError() == 87, 2);
    CHECK(!GetCharABCWidthsFloatA(dc, 0x817e, 0x817f, values) && GetLastError() == 1113, 3);
    CHECK(!GetCharABCWidthsFloatA(dc, 0, 256, values) && GetLastError() == 50, 4);
    CHECK(!GetCharABCWidthsFloatW(0, 65, 65, values) && GetLastError() == 6, 5);
    CHECK(!GetCharABCWidthsFloatW(dc, 65, 65, 0) && GetLastError() == 87, 6);
    CHECK(!GetCharABCWidthsW(dc, 0, 256, values) && GetLastError() == 50, 7);
    CHECK(!GetCharABCWidthsA(dc, 0x817e, 0x817f, values) && GetLastError() == 1113 &&
              values[0].before == 13,
          8);
    values[257].before = 404;
    CHECK(GetCharABCWidthsFloatW(dc, 0, 255, values + 1) && values[257].before == 404, 9);
    inspect(dc, GetCharABCWidthsFloatA, GetCharABCWidthsFloatW);
    inspect(dc, GetCharABCWidthsA, GetCharABCWidthsW);
    static const int height[] = {1, 17, 32, 64, 24};
    for (U i = 0; i < 5; i++) {
        H f = CreateFontW(-height[i], i == 2 ? 10 : 0, 0, 0, i == 2 ? 700 : 400, i == 1, i == 4,
                          i == 4, 128, 0, 0, 0, 0, L"IB16");
        H old = SelectObject(dc, f);
        CHECK(f && old, 21);
        inspect(dc, GetCharABCWidthsFloatA, GetCharABCWidthsFloatW);
        inspect(dc, GetCharABCWidthsA, GetCharABCWidthsW);
        CHECK(SelectObject(dc, old) == f && DeleteObject(f), 22);
    }
    CHECK(DeleteDC(dc), 23);
    ExitProcess(0);
}
