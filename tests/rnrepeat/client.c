#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    write_value(root, 11);
    subscribe(root, LastSet);
    write_value(root, 11);
    sample(signal, 100);
    reset(signal);
    write_value(root, 12);
    sample(signal, 100);
    complete();
}
