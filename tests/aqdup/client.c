#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    H me = GetCurrentProcess(), copy;
    CHECK(DuplicateHandle(me, file, me, &copy, 0, 0, 2), 70);
    get.event = ev();
    pending(&get, data, 7);
    drop(file);
    file = copy;
    transmit("DUP", 3);
    ready(&get);
    sent();
    drop(get.event);
    close_pair();
}
