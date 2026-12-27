// Compare the same Japanese label through both entry points. No native
// font or pixel leaves this program. The only output is lengths and
// equality/coverage observations in the standard fixed-width record.
#include "../txbase/api.h"
API U GetACP(void);

void start(void) {
    CHECK(GetACP() == 932, 41);
    char ansi[] = "\x93\xfa\x96\x7b"
                  "A";
    W wide[] = L"日本A";
    init(&dst, 96, -48, 32);
    init(&src, 96, -48, 32);
    colors(D, 2);
    colors(S, 2);
    Point a, w;
    CHECK(GetTextExtentPoint32A(D, ansi, 5, &a), 42);
    CHECK(GetTextExtentPoint32W(S, wide, 3, &w), 43);
    note(a.x == w.x && a.y == w.y);
    note(a.x);
    note(a.y);
    enum { N = 96 * 48 };
    U *dstp = (U *)dst.data, *srcp = (U *)src.data;
    for (U i = 0; i < N; i++)
        dstp[i] = srcp[i] = 0x174513;
    CHECK(TextOutA(D, 1, 1, ansi, 4), 44);
    CHECK(TextOutW(S, 1, 1, wide, 2), 45);
    Rect ra = {2, 24, 94, 46}, rw = ra;
    Params pa = {sizeof pa, 0, 1, 1, 0}, pw = pa;
    U fa = DrawTextExA(D, ansi, 5, &ra, Single | Center, &pa);
    U fw = DrawTextExW(S, wide, 3, &rw, Single | Center, &pw);
    note(fa);
    note(fw);
    note(pa.used);
    note(pw.used);
    flush();
    U diff = 0, ink = 0;
    for (U i = 0; i < N; i++) {
        diff += (dstp[i] & 0xffffff) != (srcp[i] & 0xffffff);
        ink += (dstp[i] & 0xffffff) == 0x674523;
    }
    note(!diff);
    note(!!ink);
    finish();
}
