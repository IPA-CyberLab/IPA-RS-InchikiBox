#include "../fxadd/api.h"
void start(void) {
    open_watch();
    CHECK(extended(file, sizeof bytes, Files, 0, 2, 0), 93);
    add(A);
    expected = identity(A);
    inspect_ex(file);
    add(B);
    erase(A);
    CHECK(extended(file, sizeof bytes, Files, 0, 2, 0), 94);
    expected = identity(B);
    inspect_ex(file);
    erase(B);
    close_watch();
}
