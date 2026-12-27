#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Dirs, 0);
    add(A);
    note(WaitForSingleObject(get.event, 0));
    nest();
    inspect_changes();
    listen_for(Dirs, 0);
    tidy();
    inspect_changes();
    erase(A);
    close_watch();
}
