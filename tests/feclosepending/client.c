#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    add(OLD);
    inspect_changes();
    listen_for(Files, 0);
    drop(file);
    file = 0;
    note(WaitForSingleObject(get.event, 1300));
    report(&get);
    erase(OLD);
    close_watch();
}
