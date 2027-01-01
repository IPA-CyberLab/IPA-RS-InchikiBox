// Compare each device's own realized font. Keep the three actual fields
// for the letter A and a space so different rasterizers can be distinguished.
#include "../fontabc/api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
API void SetLastError(U);
int _fltused;
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static float value(U bits) {
    union {
        float f;
        U u;
    } x = {.u = bits};
    return x.f;
}
static int equal(Width a, Width b) {
    return a.before == b.before && a.black == b.black && a.after == b.after;
}
static void measure(H dc) {
    U tm[15], w[3];
    CHECK(GetTextMetricsW(dc, tm), 3);
    field((((Byte *)tm)[55] & 4) != 0);
    Width a[5], b[5], i, j, space;
    a[0].after = b[0].after = 33;
    a[4].before = b[4].before = 44;
    int ok = GetCharABCWidthsFloatA(dc, 65, 67, a + 1);
    int wk = GetCharABCWidthsFloatW(dc, 65, 67, b + 1);
    field(ok != 0);
    field(wk != 0);
    CHECK(a[0].after == 33 && b[0].after == 33 && a[4].before == 44 && b[4].before == 44, 4);
    int same = ok && wk, fit = wk && GetCharWidthFloatW(dc, 65, 67, w);
    for (U k = 1; k <= 3; k++) {
        same = same && equal(a[k], b[k]);
        fit = fit && value(b[k].before) + value(b[k].black) + value(b[k].after) == value(w[k - 1]);
    }
    field(same);
    field(fit);
    SetLastError(761);
    int ia = GetCharABCWidthsA(dc, 65, 65, &i);
    U ea = GetLastError();
    SetLastError(761);
    int iw = GetCharABCWidthsW(dc, 65, 65, &j);
    U ew = GetLastError();
    field(ia != 0);
    field(iw != 0);
    field(ia && iw && equal(i, j));
    field(ia ? 0 : ea);
    field(iw ? 0 : ew);
    field(wk ? b[1].before : 0);
    field(wk ? b[1].black : 0);
    field(wk ? b[1].after : 0);
    int sw = GetCharABCWidthsFloatW(dc, 32, 32, &space);
    field(sw != 0);
    field(sw ? space.before : 0);
    field(sw ? space.black : 0);
    field(sw ? space.after : 0);
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 1);
    measure(dc);
    H f = CreateFontW(-24, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    H old = SelectObject(dc, f);
    CHECK(f && old, 2);
    measure(dc);
    CHECK(SelectObject(dc, old) == f && DeleteObject(f) && DeleteDC(dc), 5);
    finish(0);
}
