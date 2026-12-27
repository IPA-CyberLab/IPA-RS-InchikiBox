#include "../fdadd/api.h"
void start(void) {
    open_watch();
    nest();
    listen_for(Files, 1);
    add(DEEP);
    inspect_changes();
    erase(DEEP);
    tidy();
    close_watch();
}
