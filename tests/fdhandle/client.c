#include "../fdadd/api.h"
void start(void) {
    open_watch();
    drop(get.event);
    get.event = 0;
    listen_for(Files, 0);
    note(WaitForSingleObject(file, 0));
    add(B);
    inspect_changes();
    erase(B);
    close_watch();
}
