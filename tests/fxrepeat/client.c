#include "../fxadd/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 51);
    nest();
    h = watch_at(SUB, 0, Files);
    CHECK(h != Invalid, 96);
    tidy();
    sample(h, 300);
    next_change(h);
    sample(h, 100);
    next_change(h);
    end_watch(h);
    close_watch();
}
