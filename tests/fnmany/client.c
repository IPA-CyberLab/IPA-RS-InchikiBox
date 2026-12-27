#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    first(Files, 0);
    add(A);
    sample(h, 700);
    erase(A);
    add(B);
    erase(B);
    next_change(h);
    sample(h, 100);
    next_change(h);
    sample(h, 0);
    end_watch(h);
    close_watch();
}
