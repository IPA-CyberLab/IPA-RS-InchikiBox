#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    first(Dirs, 0);
    add(A);
    sample(h, 0);
    nest();
    sample(h, 700);
    next_change(h);
    erase(A);
    sample(h, 0);
    tidy();
    sample(h, 700);
    end_watch(h);
    close_watch();
}
