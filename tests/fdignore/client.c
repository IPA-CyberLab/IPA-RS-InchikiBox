#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    nest();
    note(WaitForSingleObject(get.event, 0));
    add(OUTSIDE);
    note(WaitForSingleObject(get.event, 0));
    add(A);
    inspect_changes();
    erase(OUTSIDE);
    erase(A);
    tidy();
    close_watch();
}
