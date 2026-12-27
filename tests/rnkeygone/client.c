#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    other = branch(root, Branch);
    subscribe(other, LastSet);
    gone(root, Branch);
    sample(signal, 500);
    reset(signal);
    subscribe(other, LastSet);
    sample(signal, 0);
    shut(other);
    sample(signal, 100);
    complete();
}
