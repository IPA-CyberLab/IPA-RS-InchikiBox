// Compare zero-byte operations with an in-range access and an EOF read.
#include "../ntcursor/position.h"
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 15);
    sample(b, e, 2, 0, 0);
    sample(b, e, 2, 0, 1);
    sample(b, e, 2, 1, 0);
    sample(b, e, 2, 0, 0);
    sample(b, e, 2, 0, 1);
    sample(b, e, 12, 0, 0);
    sample(b, e, 12, 0, 1);
    sample(b, 0, 12, 0, 0);
    sample(b, 0, 12, 0, 1);
    sample(b, 0, 11, 1, 0);
    sample(b, e, 3, 1, 0);
    close_all(a, b, e);
}
