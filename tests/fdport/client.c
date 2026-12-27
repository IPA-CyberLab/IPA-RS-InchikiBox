#include "../fdadd/api.h"
void start(void) {
    open_watch();
    drop(get.event);
    get.event = 0;
    attach(file, Key);
    listen_for(Files, 0);
    add(OLD);
    take(1500);
    report(&get);
    if (item == &get)
        records(bytes, size);
    erase(OLD);
    close_watch();
}
