#include "../fxadd/api.h"
void start(void) {
    open_watch();
    nest();
    expected = identity(SUB);
    CHECK(extended(file, sizeof bytes, Dirs, 0, 2, 0), 93);
    tidy();
    inspect_ex(file);
    close_watch();
}
