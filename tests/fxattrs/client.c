#include "../fxadd/api.h"
void start(void) {
    open_watch();
    add(A);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Attr, 0, 2, 0), 93);
    CHECK(SetFileAttributesW(A, 2), 82);
    inspect_ex(file);
    erase(A);
    close_watch();
}
