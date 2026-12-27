#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    attach(file, Key);
    pending(&get, data, 5);
    outcome(CancelIoEx(file, &get));
    take(1200);
    observe(&get);
    sent();
    take(0);
    drop(port);
    close_pair();
}
