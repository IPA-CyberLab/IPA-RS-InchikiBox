#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    subscribe(root, Name);
    other = branch(root, Branch);
    sample(signal, 500);
    reset(signal);
    subscribe(root, LastSet);
    write_value(root, 11);
    sample(signal, 100);
    shut(other);
    gone(root, Branch);
    sample(signal, 100);
    complete();
}
