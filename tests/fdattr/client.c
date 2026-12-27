#include "../fdadd/api.h"
void start(void) {
    open_watch();
    add(A);
    listen_for(Attr, 0);
    CHECK(SetFileAttributesW(A, 2), 77);
    inspect_changes();
    CHECK(SetFileAttributesW(A, 128), 78);
    erase(A);
    close_watch();
}
