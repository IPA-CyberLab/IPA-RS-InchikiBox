#include "../fxadd/api.h"
void start(void) {
    open_watch();
    add(B);
    expected = identity(B);
    CHECK(extended(file, sizeof bytes, Files, 0, 2, 0), 93);
    erase(B);
    inspect_ex(file);
    close_watch();
}
