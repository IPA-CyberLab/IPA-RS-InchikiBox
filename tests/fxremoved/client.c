#include "../fxadd/api.h"
void start(void) {
    open_watch();
    nest();
    H d = dir(SUB, 1);
    CHECK(extended(d, sizeof bytes, Files, 0, 2, 0), 93);
    int ok = RemoveDirectoryW(SUB);
    outcome(ok);
    inspect_ex(d);
    drop(d);
    if (!ok)
        tidy();
    close_watch();
}
