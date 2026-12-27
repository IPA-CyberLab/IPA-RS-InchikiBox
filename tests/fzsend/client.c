#include "../fyshort/api.h"
void start(void) {
    open_watch();
    add(A);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Files, 1, 3, 0), 93);
    move(A, OUTSIDE);
    inspect_ex(file);
    erase(OUTSIDE);
    close_watch();
}
