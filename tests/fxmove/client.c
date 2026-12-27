#include "../fxadd/api.h"
void start(void) {
    open_watch();
    add(OLD);
    expected = identity(OLD);
    CHECK(extended(file, sizeof bytes, Files, 0, 2, 0), 93);
    move(OLD, B);
    inspect_ex(file);
    erase(B);
    close_watch();
}
