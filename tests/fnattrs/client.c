#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    add(A);
    first(Attr, 0);
    CHECK(SetFileAttributesW(A, 2), 93);
    sample(h, 700);
    end_watch(h);
    CHECK(SetFileAttributesW(A, 128), 94);
    erase(A);
    close_watch();
}
