#include "../fxadd/api.h"
void start(void) {
    open_watch();
    add(A);
    add(B);
    expected = identity(B);
    CHECK(extended(file, sizeof bytes, Files, 0, 2, 0), 93);
    CHECK(MoveFileExW(A, B, 1), 83);
    inspect_ex(file);
    erase(B);
    close_watch();
}
