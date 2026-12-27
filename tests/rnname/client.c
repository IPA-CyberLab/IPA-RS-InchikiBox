#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    subscribe(root, Name);
    write_value(root, 12);
    sample(signal, 0);
    other = branch(root, Branch);
    sample(signal, 500);
    reset(signal);
    subscribe(root, Name);
    write_value(other, 1);
    sample(signal, 0);
    shut(other);
    gone(root, Branch);
    sample(signal, 500);
    complete();
}
