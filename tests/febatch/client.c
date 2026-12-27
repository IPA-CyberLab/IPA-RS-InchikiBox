#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    add(B);
    inspect_changes();
    move(B, OLD);
    erase(OLD);
    add(A);
    erase(A);
    listen_for(Files, 0);
    inspect_changes();
    close_watch();
}
