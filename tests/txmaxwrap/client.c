// Compare measured width with the widest actual word on this DC.
// Do not assume that X, Y and Z share an advance across fonts.
#include "../txbase/api.h"
static void width(const W *s, const W *a, const W *b, const W *c, int add) {
    int start = extent(a), middle = extent(b), last = extent(c);
    int widest = start > middle ? start : middle;
    if (last > widest)
        widest = last;
    int room = add < 0 ? 3 : start + add;
    Rect r = {7, 9, 7 + room, 9 + metrics.height * 8};
    Params params = {sizeof params, 0, 0, 0, 0x7777};
    int n = length(s);
    W line[32];
    CHECK(n < 32, 42);
    for (int i = 0; i <= n; i++)
        line[i] = s[i];
    int h = DrawTextExW(D, line, -1, &r, Measure | Wrap, &params);
    int w = r.right - r.x;
    note(h / metrics.height);
    note(r.x == 7 && r.y == 9 && r.bottom == 9 + h);
    note(params.used);
    note(w == widest);
    note(w < widest);
    note(w > widest);
    note(w == start);
    note(w == middle);
    note(w == last);
    note(w <= room);
}
void start(void) {
    prepare();
    width(L"XX YY ZZ", L"XX", L"YY", L"ZZ", 1);
    width(L"YY XX ZZ", L"YY", L"XX", L"ZZ", 1);
    width(L"ZZ YY XX", L"ZZ", L"YY", L"XX", 1);
    width(L"XXX YYY", L"XXX", L"YYY", L"", -1);
    width(L"YYY XXX", L"YYY", L"XXX", L"", -1);
    width(L"ZZZ YYY", L"ZZZ", L"YYY", L"", -1);
    width(L"XX XXX XX", L"XX", L"XXX", L"XX", 1);
    width(L"XX XX XXX", L"XX", L"XX", L"XXX", 1);
    width(L"XXX XX XX", L"XXX", L"XX", L"XX", 1);
    finish();
}
