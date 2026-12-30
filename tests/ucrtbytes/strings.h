// Both operands are complete, initialized NUL-terminated strings. Vary
// the offset without changing the input bytes seen by the function.
#include "../ucrtdll/api.h"
API int strncmp(const char *, const char *, Q);
static _Alignas(16) char a[128], b[128];
static void compare(D left, D right, D prefix, D x, D y, D tail_x, D tail_y, D count) {
    char *l = a + left, *r = b + right;
    CHECK(left + prefix + 2 < COUNT(a) && right + prefix + 2 < COUNT(b) &&
              count <= COUNT(a) - left && count <= COUNT(b) - right,
          7);
    for (D i = 0; i < prefix; i++)
        l[i] = r[i] = 'Q';
    l[prefix] = (char)x;
    r[prefix] = (char)y;
    l[prefix + 1] = (char)tail_x;
    r[prefix + 1] = (char)tail_y;
    l[prefix + 2] = r[prefix + 2] = 0;
    note(strncmp(l, r, count));
}
