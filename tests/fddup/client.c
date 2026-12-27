#include "../fdadd/api.h"
void start(void) {
    open_watch();
    H copy = 0;
    CHECK(DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &copy, 0, 0, 2), 75);
    listen_for(Files, 0);
    drop(file);
    file = copy;
    add(A);
    inspect_changes();
    erase(A);
    close_watch();
}
