#include "../anwait/api.h"
static Overlap third;
void start(void) {
    start_pair(0);
    attach(file, Key);
    pending(&get, data, 1);
    pending(&put, data + 1, 1);

    pending(&third, data + 3, 1);
    outcome(CancelIoEx(file, 0));
    take(1200);
    take(1200);
    take(1200);
    observe(&get);
    observe(&put);
    observe(&third);
    drop(port);
    close_pair();
}
