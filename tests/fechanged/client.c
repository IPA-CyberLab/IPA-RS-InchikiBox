#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    add(A);
    inspect_changes();
    if (watch(file, bytes, sizeof bytes, Dirs, 0, &get, 0)) {
        nest();
        note(WaitForSingleObject(get.event, 50));
        add(B);
        inspect_changes();
        tidy();
        erase(B);
    }
    erase(A);
    close_watch();
}
