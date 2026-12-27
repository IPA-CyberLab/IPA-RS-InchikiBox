#include "../fdadd/api.h"
void start(void) {
    open_watch();
    H out = create(A);
    listen_for(WriteTime, 0);
    store_byte(out);
    drop(out);
    inspect_changes();
    erase(A);
    close_watch();
}
