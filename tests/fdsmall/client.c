#include "../fdadd/api.h"
void start(void) {
    open_watch();
    CHECK(watch(file, bytes, 12, Files, 0, &get, 0), 73);
    add(OLD);
    inspect_changes();
    listen_for(Files, 0);
    add(B);
    inspect_changes();
    erase(OLD);
    erase(B);
    close_watch();
}
