#include "api.h"
void start(void) {
    begin();
    signal = event(0);
    subscribe(root, LastSet);
    sample(signal, 0);
    write_value(root, 11);
    sample(signal, 500);
    sample(signal, 0);
    reset(signal);
    write_value(root, 12);
    sample(signal, 0);
    subscribe(root, LastSet);
    sample(signal, 0);
    write_value(root, 13);
    sample(signal, 500);
    complete();
}
