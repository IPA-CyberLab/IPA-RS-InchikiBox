#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    other = branch(root, Branch);
    observe(root, 1, Name, signal, 1);
    H leaf = branch(other, L"水曜");
    sample(signal, 500);
    shut(leaf);
    gone(other, L"水曜");
    shut(other);
    gone(root, Branch);
    complete();
}
