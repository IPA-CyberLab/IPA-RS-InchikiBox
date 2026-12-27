#include "../fdadd/api.h"
void start(void) {
    open_watch();
    add(B);
    listen_for(Files, 0);
    erase(B);
    inspect_changes();
    close_watch();
}
