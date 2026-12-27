#include "../fxadd/api.h"
void start(void) {
    open_watch();
    add(A);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Files, 0, 3, 0), 93);
    move(A, OLD);
    inspect_ex(file);
    erase(OLD);
    close_watch();
}
