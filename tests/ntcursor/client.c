#include "position.h"
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 15);
    sample(b, 0, 10, 2, 0);
    sample(b, 0, 12, 2, 0);
    sample(b, e, 12, 2, 0);
    sample(b, e, 10, 0, 0);
    sample(b, e, 9, 3, 0);
    sample(b, 0, 10, 1, 0);
    sample(b, e, 10, 1, 0);
    sample(b, 0, 12, 2, 1);
    sample(b, e, 13, 2, 0);
    sample(b, e, 14, 1, 0);
    sample(b, e, 20, 1, 0);
    close_all(a, b, e);
}
