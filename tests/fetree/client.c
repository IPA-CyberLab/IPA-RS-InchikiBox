#include "../fdadd/api.h"
void start(void) {
    open_watch();
    nest();
    listen_for(Files, 0);
    add(A);
    inspect_changes();
    if (watch(file, bytes, sizeof bytes, Files, 1, &get, 0)) {
        add(DEEP);
        note(WaitForSingleObject(get.event, 50));
        add(B);
        inspect_changes();
        erase(DEEP);
        erase(B);
    }
    erase(A);
    tidy();
    close_watch();
}
