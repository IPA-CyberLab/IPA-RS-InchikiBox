#include "../ntcursor/position.h"
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 15);
    sample(b, e, 2, 1, 0);
    sample(b, e, 2, 1, 0);
    sample(b, 0, 3, 1, 0);
    sample(a, e, 2, 1, 0);
    sample(a, 0, 3, 1, 0);
    sample(b, e, 1, 2, 1);
    sample(b, 0, 9, 2, 1);
    sample(b, 0, 2, 1, 0);
    sample(b, e, 9, 2, 1);
    sample(a, e, 9, 2, 0);
    sample(a, 0, 12, 2, 0);
    close_all(a, b, e);
}
