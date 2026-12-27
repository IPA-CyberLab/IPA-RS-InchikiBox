#include "../fdadd/api.h"
void start(void) {
    open_watch();
    add(A);
    add(B);
    listen_for(Files, 0);
    CHECK(MoveFileExW(A, B, 1), 91);
    inspect_changes();
    listen_for(Files, 0);
    add(OLD);
    inspect_changes();
    erase(OLD);
    erase(B);
    close_watch();
}
