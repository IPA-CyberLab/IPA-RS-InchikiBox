#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    get.event = ev();
    pending(&get, data, 8);
    inspect(file, &get, 0, 0);
    inspect(file, &get, 8, 0);
    same(1023);
    inspect(file, &get, 120, 1);
    note(SleepEx(0, 1));
    transmit("ab", 2);
    inspect(file, &get, 1200, 1);
    sent();
    drop(get.event);
    close_pair();
}
