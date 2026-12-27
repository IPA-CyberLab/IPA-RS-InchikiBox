#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    add(A);
    first(Files, 0);
    move(A, B);
    sample(h, 700);
    next_change(h);
    sample(h, 0);
    erase(B);
    sample(h, 700);
    end_watch(h);
    close_watch();
}
