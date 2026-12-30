// Compare duplication before the first data transfer to an independent
// open. Also close the original before reading via the duplicate.
#include "../ntcursor/position.h"
API H GetCurrentProcess(void);
API int DuplicateHandle(H, H, H, H *, D, int, D);
static H copy_handle(H f) {
    H p = GetCurrentProcess(), copy;
    CHECK(DuplicateHandle(p, f, p, &copy, 0, 0, 2), 16);
    return copy;
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 15);
    H d = copy_handle(b);
    sample(d, e, 11, 1, 0);
    sample(b, e, 2, 1, 0);
    sample(d, e, 11, 1, 0);
    sample(d, e, 2, 1, 1);
    sample(b, e, 2, 1, 0);
    CHECK(CloseHandle(b), 17);
    sample(d, 0, 11, 1, 0);
    sample(d, e, 3, 1, 0);
    b = fresh(0xc0000000, 3);
    sample(b, e, 11, 1, 0);
    sample(b, e, 2, 1, 1);
    sample(b, e, 11, 1, 0);
    CHECK(CloseHandle(d), 19);
    d = copy_handle(b);
    sample(d, 0, 2, 1, 0);
    CHECK(CloseHandle(d), 20);
    close_all(a, b, e);
}
