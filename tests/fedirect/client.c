#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    add(B);
    inspect_changes();
    add(OLD);
    CHECK(watch(file, bytes, 12, Files, 0, &get, 0), 94);
    inspect_changes();
    listen_for(Files, 0);
    erase(B);
    inspect_changes();
    erase(OLD);
    close_watch();
}
