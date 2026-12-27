#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    second = event(0);
    subscribe(root, Name);
    observe(root, 0, LastSet, second, 1);
    write_value(root, 11);
    sample(signal, 0);
    sample(second, 100);
    other = branch(root, Branch);
    sample(signal, 500);
    sample(second, 100);
    shut(other);
    gone(root, Branch);
    complete();
}
