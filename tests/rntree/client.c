#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    other = branch(root, Branch);
    observe(root, 1, LastSet, signal, 1);
    write_value(other, 11);
    sample(signal, 500);
    shut(other);
    gone(root, Branch);
    complete();
}
