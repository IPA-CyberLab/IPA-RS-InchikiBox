#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    put.event = ev();
    CHECK(watch(file, other, sizeof other, Files, 0, &put, 0), 94);
    add(A);
    note(WaitForSingleObject(get.event, 50));
    note(WaitForSingleObject(put.event, 0));
    add(B);
    inspect_changes();
    seen(file, &put, other);
    erase(A);
    erase(B);
    close_watch();
}
