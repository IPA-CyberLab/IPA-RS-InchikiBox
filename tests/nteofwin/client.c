#include "../ntresult/result.h"
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 10);
    inspect(b, 0, 10, 1, 0);
    inspect(b, e, 10, 1, 0);
    inspect(b, e, 12, 1, 0);
    inspect(b, 0, 12, 0, 0);
    inspect(b, e, 12, 0, 1);
    inspect(b, 0, 1, 0, 0);
    inspect(b, e, 9, 2, 0);
    inspect(b, e, 10, 1, 0);
    inspect(b, e, 10, 1, 1);
    inspect(b, e, 12, 1, 0);
    close_all(a, b, e);
}
