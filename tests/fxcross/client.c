#include "../fxadd/api.h"
void start(void) {
    open_watch();
    nest();
    add(A);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Files, 1, 2, 0), 93);
    move(A, DEEP);
    inspect_ex(file);
    erase(DEEP);
    tidy();
    close_watch();
}
