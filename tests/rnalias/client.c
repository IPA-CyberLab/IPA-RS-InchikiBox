#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    H me = GetCurrentProcess();
    CHECK(DuplicateHandle(me, signal, me, &second, 0, 0, 2), 76);
    subscribe(root, LastSet);
    drop(signal);
    signal = 0;
    write_value(root, 11);
    sample(second, 500);
    complete();
}
