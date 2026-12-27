#include "../fdadd/api.h"
void start(void) {
    open_watch();
    attach(file, Key);
    listen_for(Files, 0);
    add(A);
    inspect_changes();
    take(900);
    erase(A);
    close_watch();
}
