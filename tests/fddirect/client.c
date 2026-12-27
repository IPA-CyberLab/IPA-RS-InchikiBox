#include "../fdadd/api.h"
void start(void) {
    open_watch();
    nest();
    listen_for(Files, 0);
    add(DEEP);
    note(WaitForSingleObject(get.event, 0));
    add(B);
    inspect_changes();
    erase(B);
    erase(DEEP);
    tidy();
    close_watch();
}
