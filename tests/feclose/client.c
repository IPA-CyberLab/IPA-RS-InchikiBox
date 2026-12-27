#include "../fdadd/api.h"
void start(void) {
    open_watch();
    attach(file, Key);
    listen_for(Files, 0);
    drop(file);
    file = 0;
    take(1100);
    report(&get);
    note(WaitForSingleObject(get.event, 0));
    close_watch();
}
