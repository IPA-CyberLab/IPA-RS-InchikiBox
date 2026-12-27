#include "../fdadd/api.h"
void start(void) {
    open_watch();
    listen_for(Files, 0);
    outcome(CancelIoEx(file, &put));
    note(WaitForSingleObject(get.event, 0));
    outcome(CancelIoEx(file, &get));
    inspect_changes();
    outcome(CancelIoEx(file, &get));
    close_watch();
}
