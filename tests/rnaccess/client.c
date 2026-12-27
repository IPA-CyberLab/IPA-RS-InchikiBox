#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    H me = GetCurrentProcess();
    CHECK(DuplicateHandle(me, signal, me, &second, 0x100000, 0, 0), 76);
    observe(root, 0, LastSet, second, 1);
    write_value(root, 11);
    sample(signal, 100);
    complete();
}
