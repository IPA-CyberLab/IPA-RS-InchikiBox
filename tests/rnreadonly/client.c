#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    other = reopen(1);
    subscribe(other, LastSet);
    write_value(root, 12);
    sample(signal, 0);
    shut(other);
    sample(signal, 0);
    complete();
}
