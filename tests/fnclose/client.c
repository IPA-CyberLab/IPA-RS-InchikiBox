#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    first(Files, 0);
    end_watch(h);
    add(A);
    erase(A);
    first(Files, 0);
    sample(h, 0);
    end_watch(h);
    close_watch();
}
