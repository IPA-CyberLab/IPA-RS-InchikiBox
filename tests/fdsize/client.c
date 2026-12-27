#include "../fdadd/api.h"
void start(void) {
    open_watch();
    H out = create(OLD);
    listen_for(Size, 0);
    store_byte(out);
    drop(out);
    inspect_changes();
    erase(OLD);
    close_watch();
}
