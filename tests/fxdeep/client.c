#include "../fxadd/api.h"
void start(void) {
    open_watch();
    nest();
    CHECK(extended(file, sizeof bytes, Files, 1, 2, 0), 93);
    add(DEEP);
    expected = identity(DEEP);
    parent = identity(SUB);
    inspect_ex(file);
    erase(DEEP);
    tidy();
    close_watch();
}
