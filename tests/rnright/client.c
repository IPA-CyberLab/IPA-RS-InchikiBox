#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    other = reopen(Notify);
    subscribe(other, LastSet);
    write_value(root, 12);
    sample(signal, 500);
    shut(other);
    complete();
}
