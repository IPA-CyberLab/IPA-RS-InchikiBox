#include "../fdadd/api.h"
void start(void) {
    open_watch();
    nest();
    add(DEEP);
    listen_for(Files, 1);
    move(DEEP, A);
    inspect_changes();
    erase(A);
    tidy();
    close_watch();
}
