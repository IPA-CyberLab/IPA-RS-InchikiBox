#include "../fxadd/api.h"
void start(void) {
    open_watch();
    nest();
    expected = identity(SUB);
    CHECK(extended(file, sizeof bytes, Dirs, 0, 2, 0), 93);
    move(SUB, B);
    inspect_ex(file);
    CHECK(RemoveDirectoryW(B), 94);
    close_watch();
}
