#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    other = reopen(ALL);
    second = event(0);
    subscribe(root, LastSet);
    observe(other, 0, LastSet, second, 1);
    write_value(root, 11);
    sample(signal, 500);
    sample(second, 500);
    shut(other);
    complete();
}
