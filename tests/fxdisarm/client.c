#include "../fxadd/api.h"
void start(void) {
    open_watch();
    nest();
    H d = dir(SUB, 1);
    CHECK(watch(d, bytes, sizeof bytes, Files, 0, &get, 0), 93);
    int ok = RemoveDirectoryW(SUB);
    outcome(ok);
    inspect_ex(d);
    drop(d);
    if (!ok)
        tidy();
    close_watch();
}
