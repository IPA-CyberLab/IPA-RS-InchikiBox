#include "../fxadd/api.h"
void start(void) {
    open_watch();
    CHECK(extended(file, sizeof bytes, Dirs, 0, 2, 0), 93);
    nest();
    expected = identity(SUB);
    inspect_ex(file);
    tidy();
    close_watch();
}
