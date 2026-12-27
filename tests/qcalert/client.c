#include "../qcpost/api.h"
void start(void) {
    new_port(1);
    same(901);
    batch(1, 20, 0);
    batch(2, 2000, 1);
    note(SleepEx(0, 1));
    post(33, Key, &put);
    same(902);
    batch(2, 2000, 1);
    note(SleepEx(0, 1));
    take(0);
    drop(port);
    finish();
}
