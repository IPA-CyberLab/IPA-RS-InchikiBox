#include "api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    first(Files, 0);
    sample(h, 0);
    add(A);
    sample(h, 700);
    sample(h, 0);
    next_change(h);
    sample(h, 0);
    erase(A);
    sample(h, 700);
    end_watch(h);
    close_watch();
}
