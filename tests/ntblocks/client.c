#include "../ntcursor/position.h"
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e && LockFile(a, 2, 0, 2, 0), 15);
    sample(b, e, 2, 1, 0);
    sample(b, e, 2, 1, 1);
    sample(b, e, 12, 1, 0);
    sample(b, e, 0, 2, 1);
    sample(b, e, 2, 1, 1);
    sample(b, 0, 12, 1, 0);
    CHECK(UnlockFile(a, 2, 0, 2, 0), 16);
    sample(b, e, 0, 1, 0);
    sample(b, e, 12, 1, 0);
    sample(b, e, 2, 1, 1);
    sample(b, e, 0, 1, 0);
    sample(b, e, 12, 1, 0);
    close_all(a, b, e);
}
