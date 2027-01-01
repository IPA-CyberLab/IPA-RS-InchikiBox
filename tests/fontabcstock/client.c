// Check realized stock fonts separately. In particular, measure integer
// ABC support and the TrueType bit independently on the same HDC.
#include "../fontabc/api.h"
typedef U D;
typedef H Q;
#include "../msipkg/report.h"
API void SetLastError(U);
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static Width a[97], w[97];
static int advances[95];
static void measure(H dc, int index) {
    H font = GetStockObject(index), old = SelectObject(dc, font);
    CHECK(font && old, 2);
    U tm[15];
    CHECK(GetTextMetricsW(dc, tm), 3);
    a[0].after = w[0].after = 37;
    a[96].before = w[96].before = 53;
    SetLastError(761);
    int ansi = GetCharABCWidthsA(dc, 32, 126, a + 1);
    U ea = GetLastError();
    SetLastError(761);
    int wide = GetCharABCWidthsW(dc, 32, 126, w + 1);
    U ew = GetLastError();
    CHECK(a[0].after == 37 && w[0].after == 37 && a[96].before == 53 && w[96].before == 53, 4);
    int same = ansi && wide;
    int fit = wide && GetCharWidth32W(dc, 32, 126, advances);
    for (int i = 1; i <= 95; i++) {
        same = same && a[i].before == w[i].before && a[i].black == w[i].black &&
               a[i].after == w[i].after;
        fit = fit && w[i].before + w[i].black + w[i].after == (U)advances[i - 1];
    }
    field(index);
    field(!!(((Byte *)tm)[55] & 4));
    field(!!ansi);
    field(!!wide);
    field(ansi ? 0 : ea);
    field(wide ? 0 : ew);
    field(same);
    field(fit);
    field(wide ? w[34].before : 0);
    field(wide ? w[34].black : 0);
    field(wide ? w[34].after : 0);
    CHECK(SelectObject(dc, old) == font, 5);
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 1);
    for (int i = 10; i <= 17; i++)
        if (i != 15)
            measure(dc, i);
    CHECK(DeleteDC(dc), 6);
    finish(0);
}
