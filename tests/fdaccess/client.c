#include "../fdadd/api.h"
void start(void) {
    start_watch(0);
    if (watch(file, bytes, sizeof bytes, Files, 0, &get, 0)) {
        outcome(CancelIoEx(file, &get));
        inspect_changes();
    }
    report(&get);
    close_watch();
}
