#include "../fsspace/volume.h"
API U GetFinalPathNameByHandleW(H, W *, U, U);
API U GetFinalPathNameByHandleA(H, char *, U, U);
static W result[512];
static int ends(const W *s, U count, const W *end) {
    U n = length(end);
    return count >= n && equal(s + count - n, end, n + 1);
}
static int begins(const W *s, const W *start) {
    return equal(s, start, length(start));
}
