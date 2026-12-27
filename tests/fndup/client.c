#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    first(Files, 0);
    H copy = 0;
    CHECK(DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &copy, 0, 0, 2), 95);
    end_watch(h);
    add(A);
    sample(copy, 700);
    next_change(copy);
    sample(copy, 0);
    erase(A);
    sample(copy, 700);
    end_watch(copy);
    close_watch();
}
