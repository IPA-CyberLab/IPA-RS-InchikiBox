// A new open grows the stream before the first read.
#include "../ntcursor/position.h"
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 15);
    sample(b, e, 10, 2, 1);
    sample(b, e, 12, 1, 0);
    sample(b, e, 13, 2, 1);
    sample(b, e, 14, 1, 0);
    sample(b, e, 14, 2, 1);
    sample(b, e, 14, 2, 1);
    sample(b, e, 16, 1, 0);
    sample(b, e, 0, 1, 0);
    sample(a, e, 18, 1, 1);
    sample(a, e, 19, 1, 0);
    sample(a, e, 18, 1, 0);
    close_all(a, b, e);
}
