#include "../fdadd/api.h"
void start(void) {
    open_watch();
    add(OLD);
    listen_for(Files, 0);
    move(OLD, B);
    inspect_changes();
    erase(B);
    close_watch();
}
