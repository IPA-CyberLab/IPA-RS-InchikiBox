#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    subscribe(root, 0);
    write_value(root, 19);
    sample(signal, 100);
    complete();
}
