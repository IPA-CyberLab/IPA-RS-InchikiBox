#include "../fdadd/api.h"
void start(void) {
    open_watch();
    CHECK(watch(file, bytes, 16, Files, 0, &get, 0), 94);
    add(B);
    inspect_changes();
    add(OLD);
    add(A);
    listen_for(Files, 0);
    inspect_changes();
    listen_for(Files, 0);
    erase(OLD);
    inspect_changes();
    erase(A);
    erase(B);
    close_watch();
}
