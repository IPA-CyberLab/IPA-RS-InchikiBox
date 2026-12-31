// Compare the set of local contexts without recording any system handles.
// The callback has a pointer-width LPARAM on both Windows ABIs.
#include "api.h"
typedef U D;
typedef H Q;
API void SetLastError(U);
#include "../msipkg/report.h"
static H d, x, y;
static U stop, count, mask, order;
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static int each(H ic, Word param) {
    CHECK(param == TAG, 4);
    U bit = !ic ? 0 : ic == d ? 1 : ic == x ? 2 : ic == y ? 3 : 4;
    if (count < 9)
        order = 10 * order + bit;
    mask |= 1u << bit;
    count++;
    return !stop;
}
static void walk(U thread, U first) {
    stop = first;
    count = mask = order = 0;
    SetLastError(42);
    int result = ImmEnumInputContext(thread, each, TAG);
    U saved = GetLastError();
    field(!!result);
    field(saved);
    field(count);
    field(mask);
    field(order);
}
void start(void) {
    H w = popup(0, 0);
    d = ImmGetContext(w);
    if (d)
        CHECK(ImmReleaseContext(w, d), 5);
    x = ImmCreateContext();
    y = ImmCreateContext();
    field(!!d);
    field(!!x);
    field(!!y);
    walk(0, 0);
    walk(GetCurrentThreadId(), 0);
    walk(1, 0);
    walk(0, 1);
    if (y)
        CHECK(ImmDestroyContext(y), 6);
    walk(0, 0);
    if (x)
        CHECK(ImmDestroyContext(x), 7);
    CHECK(DestroyWindow(w), 8);
    finish(0);
}
