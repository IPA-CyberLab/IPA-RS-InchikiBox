#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    CHECK(SetEvent(signal), 70);
    subscribe(root, LastSet);
    sample(signal, 0);
    write_value(root, 16);
    sample(signal, 500);
    subscribe(root, LastSet);
    sample(signal, 0);
    complete();
}
