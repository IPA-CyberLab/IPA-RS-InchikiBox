#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    other = reopen(ALL);
    subscribe(other, LastSet);
    sample(signal, 0);
    shut(other);
    sample(signal, 500);
    reset(signal);
    write_value(root, 12);
    sample(signal, 0);
    complete();
}
