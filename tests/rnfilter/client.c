#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    subscribe(root, Attributes | Security);
    write_value(root, 12);
    other = branch(root, Branch);
    shut(other);
    gone(root, Branch);
    sample(signal, 0);
    complete();
}
