#include "result.h"
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e && LockFile(a, 2, 0, 2, 0), 10);
    inspect(b, e, 2, 1, 0);
    inspect(b, e, 2, 1, 1);
    inspect(b, 0, 2, 1, 0);
    inspect(b, 0, 2, 1, 1);
    inspect(b, e, 1, 2, 0);
    inspect(b, e, 3, 2, 1);
    inspect(b, e, 4, 2, 0);
    inspect(b, e, 4, 2, 1);
    CHECK(UnlockFile(a, 2, 0, 2, 0), 11);
    inspect(b, e, 2, 1, 0);
    inspect(b, e, 2, 1, 1);
    close_all(a, b, e);
}
