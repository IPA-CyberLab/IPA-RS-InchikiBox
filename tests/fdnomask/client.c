#include "../fdadd/api.h"
void start(void) {
    open_watch();
    if (watch(file, bytes, sizeof bytes, 0, 0, &get, 0)) {
        outcome(CancelIoEx(file, &get));
        inspect_changes();
    }
    report(&get);
    close_watch();
}
