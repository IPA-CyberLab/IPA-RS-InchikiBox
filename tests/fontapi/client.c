// Keep layout and handle relationships, never ship any system font data.
#include "api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static int named(const WideFont *f, const AnsiFont *a) {
    const char *s = "IB16";
    for (U i = 0; i < 5; ++i)
        if (f->name[i] != s[i] || a->name[i] != s[i])
            return 0;
    return 1;
}
static void inspect(H dc, H other, H font, H original) {
    field(!!font);
    field(GetObjectType(font));
    field(GetObjectW(font, 0, 0));
    field(GetObjectA(font, 0, 0));
    static WideFont w;
    static AnsiFont a;
    field(GetObjectW(font, sizeof w, &w));
    field(GetObjectA(font, sizeof a, &a));
    field(w.p.height == -24 && w.p.weight == 700 && w.p.underline && w.p.charset == 1);
    field(a.p.height == -24 && a.p.weight == 700 && a.p.underline && a.p.charset == 1);
    field(named(&w, &a));
    field(SelectObject(dc, font) == original);
    H old = SelectObject(other, font);
    field(old && GetCurrentObject(dc, 6) == font && GetCurrentObject(other, 6) == font);
    static U mw[15], ma[14];
    Point aw, ww;
    int ok = GetTextMetricsW(dc, mw) && GetTextMetricsA(dc, ma) && mw[0] &&
             mw[0] == mw[1] + mw[2] && ma[0] == mw[0];
    field(ok);
    field(GetTextExtentPoint32W(dc, L"Axy", 3, &ww) && GetTextExtentPoint32A(dc, "Axy", 3, &aw) &&
          aw.x > 0 && aw.x == ww.x && aw.y == ww.y && aw.y == (int)mw[0]);
    field(SelectObject(other, old) == font);
    field(SelectObject(dc, original) == font);
    field(!!DeleteObject(font));
}
void start(void) {
    H d = CreateCompatibleDC(0), other = CreateCompatibleDC(0);
    CHECK(d && other, 2);
    H original = GetCurrentObject(d, 6);
    field(!!original);
    field(GetObjectType(original));
    static const U indices[] = {10, 11, 12, 13, 14, 16, 17};
    for (U i = 0; i < 7; ++i) {
        H h = GetStockObject(indices[i]);
        field(h && h == GetStockObject(indices[i]) && GetObjectType(h) == 6 &&
              SelectObject(d, h) == original && SelectObject(d, original) == h);
    }
    static const WideFont wide = {{-24, 0, 0, 0, 700, 0, 1, 0, 1, 0, 0, 0, 0}, L"IB16"};
    static const AnsiFont ansi = {{-24, 0, 0, 0, 700, 0, 1, 0, 1, 0, 0, 0, 0}, "IB16"};
    inspect(d, other, CreateFontIndirectW(&wide), original);
    inspect(d, other, CreateFontIndirectA(&ansi), original);
    inspect(d, other, CreateFontW(-24, 0, 0, 0, 700, 0, 1, 0, 1, 0, 0, 0, 0, L"IB16"), original);
    inspect(d, other, CreateFontA(-24, 0, 0, 0, 700, 0, 1, 0, 1, 0, 0, 0, 0, "IB16"), original);
    W wname[96];
    char aname[96];
    int w = GetTextFaceW(d, 0, 0), a = GetTextFaceA(d, 0, 0);
    field(w > 1 && w <= 96 && GetTextFaceW(d, 96, wname) == w && !wname[w - 1]);
    field(a > 1 && a <= 96 && GetTextFaceA(d, 96, aname) == a && !aname[a - 1]);
    field(DeleteDC(other) && DeleteDC(d));
    finish(0);
}
