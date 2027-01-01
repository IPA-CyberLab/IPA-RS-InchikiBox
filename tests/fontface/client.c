// Measure only counts, the position of the first NUL and write bounds.
// No bytes of a system typeface name are reported or saved.
#include "../fontapi/api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static void inspect(H dc, int wide) {
    int required = wide ? GetTextFaceW(dc, 0, 0) : GetTextFaceA(dc, 0, 0);
    field(required >= 3 && required <= 92);
    if (required < 3 || required > 92)
        required = 5;
    for (U i = 0; i < 6; i++) {
        int cap = i < 3 ? (int)i : required + (int)i - 4;
        volatile W w[96];
        volatile Byte a[96];
        for (int j = 0; j < 96; j++) {
            w[j] = 0xffff;
            a[j] = 0xff;
        }
        int n = wide ? GetTextFaceW(dc, cap, (W *)w) : GetTextFaceA(dc, cap, (char *)a);
        int length = 0;
        while (length < cap && (wide ? w[length] : a[length]))
            ++length;
        int after = 1;
        for (int j = cap; j < 96; ++j)
            after &= wide ? (w[j] == 0xffff) : (a[j] == 0xff);
        field(n == 0);
        field(length > 0);
        field(length < cap);
        field(n == length);
        field(n == length + 1);
        field(length + 1 == cap);
        field(n == required);
        field(after);
    }
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 1);
    inspect(dc, 0);
    inspect(dc, 1);
    CHECK(DeleteDC(dc), 2);
    finish(0);
}
