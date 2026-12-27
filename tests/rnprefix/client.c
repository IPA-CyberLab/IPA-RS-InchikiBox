#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    H h = branch(root, Branch L"二");
    other = branch(root, Branch);
    observe(other, 1, LastSet, signal, 1);
    write_value(h, 8);
    sample(signal, 0);
    write_value(other, 9);
    sample(signal, 500);
    shut(other);
    shut(h);
    gone(root, Branch L"二");
    gone(root, Branch);
    complete();
}
