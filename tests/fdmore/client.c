#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    add(A);
    inspect_changes();
    add(B);
    erase(A);
    move(B, OLD);
    listen_for(Files, 0);
    inspect_changes();
    erase(OLD);
    close_watch();
}
