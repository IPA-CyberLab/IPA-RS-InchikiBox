// Reopening a data stream and keeping another handle live need not
// preserve the completion behavior of the previous open.
#include "../ntcursor/position.h"
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 15);
    sample(a, e, 11, 1, 0);
    sample(a, e, 3, 1, 0);
    sample(a, e, 11, 1, 0);
    sample(b, e, 11, 1, 0);
    sample(b, e, 3, 1, 0);
    sample(b, e, 3, 1, 0);
    CHECK(CloseHandle(b), 16);
    b = fresh(0xc0000000, 3);
    sample(b, e, 11, 1, 0);
    sample(b, e, 3, 1, 0);
    CHECK(CloseHandle(a) && CloseHandle(b), 17);
    a = fresh(0xc0000000, 3);
    b = fresh(0xc0000000, 3);
    sample(a, e, 11, 1, 0);
    sample(a, e, 3, 1, 0);
    sample(b, e, 11, 1, 0);
    close_all(a, b, e);
}
