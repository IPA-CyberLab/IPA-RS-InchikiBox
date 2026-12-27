#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    get.event = ev();
    put.event = ev();
    pending(&get, data, 2);
    pending(&put, data + 2, 3);
    outcome(CancelIoEx(file, &get));
    ready(&get);
    outcome(CancelIoEx(file, &get));
    note(WaitForSingleObject(put.event, 0));
    transmit("XYZ", 3);
    ready(&put);
    sent();
    outcome(CancelIoEx(file, 0));
    drop(get.event);
    drop(put.event);
    close_pair();
}
