#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    subscribe(root, LastSet);
    other = branch(root, Branch);
    sample(signal, 0);
    write_value(other, 11);
    sample(signal, 0);
    shut(other);
    gone(root, Branch);
    sample(signal, 0);
    write_value(root, 12);
    sample(signal, 500);
    complete();
}
