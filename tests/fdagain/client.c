#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    outcome(CancelIo(file));
    inspect_changes();
    listen_for(Files, 0);
    add(B);
    inspect_changes();
    erase(B);
    close_watch();
}
