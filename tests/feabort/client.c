#include "../fdadd/api.h"
void start(void) {
    open_watch();
    attach(file, Key);
    listen_for(Files, 0);
    outcome(CancelIoEx(file, &get));
    take(1100);
    inspect_changes();
    close_watch();
}
