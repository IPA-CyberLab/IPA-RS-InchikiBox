// Report relationships in the current device's metrics. The reference
// machine need not have the same family, size, code page or rasterizer.
#include "api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static void measure(H dc, int wide) {
    Point one = {0}, all = {0}, same = {0}, p;
    int ok = wide ? GetTextExtentPointW(dc, L"A", 1, &one) : GetTextExtentPointA(dc, "A", 1, &one);
    field(ok && one.x > 0 && one.y > 0);
    ok = wide ? GetTextExtentPointW(dc, L"AAA", 3, &all) : GetTextExtentPointA(dc, "AAA", 3, &all);
    field(ok && all.x == 3 * one.x && all.y == one.y);
    ok = wide ? GetTextExtentPoint32W(dc, L"AAA", 3, &same)
              : GetTextExtentPoint32A(dc, "AAA", 3, &same);
    field(ok && same.x == all.x && same.y == all.y);
    for (int k = 0; k < 5; ++k) {
        int max = k == 4 ? one.x - 1 : k * one.x, fit = -1, dx[4];
        dx[3] = 445;
        ok = wide ? GetTextExtentExPointW(dc, L"AAA", 3, max, &fit, dx, &p)
                  : GetTextExtentExPointA(dc, "AAA", 3, max, &fit, dx, &p);
        field(!!ok);
        field((U)fit);
        field(ok && p.x == all.x && p.y == all.y);
        field(dx[3] == 445);
        U valid = ok && fit >= 0 && fit <= 3;
        for (int j = 0; valid && j < fit; j++)
            valid = dx[j] == (j + 1) * one.x;
        field(valid);
    }
    int dx[3] = {0}, fit = -1;
    ok = wide ? GetTextExtentExPointW(dc, L"AAA", 3, 0, 0, dx, &p)
              : GetTextExtentExPointA(dc, "AAA", 3, 0, 0, dx, &p);
    field(ok && dx[2] == all.x && p.x == all.x && p.y == all.y);
    ok = wide ? GetTextExtentExPointW(dc, L"AAA", 3, one.x, &fit, 0, &p)
              : GetTextExtentExPointA(dc, "AAA", 3, one.x, &fit, 0, &p);
    field(ok && fit == 1 && p.x == all.x);
    ok = wide ? GetTextExtentExPointW(dc, L"AAA", 3, 0, 0, 0, &p)
              : GetTextExtentExPointA(dc, "AAA", 3, 0, 0, 0, &p);
    field(ok && p.x == all.x && p.y == all.y);
    fit = 47;
    dx[0] = 48;
    ok = wide ? GetTextExtentExPointW(dc, L"", 0, 0, &fit, dx, &p)
              : GetTextExtentExPointA(dc, "", 0, 0, &fit, dx, &p);
    field(!!ok);
    field(ok && p.x == 0 && p.y == 0);
    field((U)fit);
    field(dx[0] == 48);
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 2);
    int charset = GetTextCharset(dc);
    U sig[7];
    sig[6] = 65;
    field(charset == GetTextCharsetInfo(dc, sig, 0));
    field(sig[6] == 65);
    field(charset == GetTextCharsetInfo(dc, 0, 0));
    measure(dc, 0);
    measure(dc, 1);
    field(!!DeleteDC(dc));
    finish(0);
}
