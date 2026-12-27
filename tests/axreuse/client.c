#include "../anwait/api.h"
static Overlap third;
void start(void) {
    start_pair(0);
    attach(file, Key);
    pending(&get, data, 1);
    pending(&put, data + 1, 1);
    CHECK(CancelIoEx(file, &get), 86);
    take(1200);
    pending(&get, data + 2, 1);
    pending(&third, data + 3, 1);
    outcome(CancelIo(file));
    take(1200);
    take(1200);
    take(1200);
    observe(&get);
    observe(&put);
    observe(&third);
    drop(port);
    close_pair();
}
