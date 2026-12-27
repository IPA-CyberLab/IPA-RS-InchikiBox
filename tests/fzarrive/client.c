#include "../fyshort/api.h"
void start(void) {
    open_watch();
    add(OUTSIDE);
    expected = identity(OUTSIDE);
    CHECK(extended(file, sizeof bytes, Files, 1, 3, 0), 93);
    move(OUTSIDE, A);
    inspect_ex(file);
    erase(A);
    close_watch();
}
