#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    other = reopen(ALL);
    shut(other);
    subscribe(other, LastSet);
    sample(signal, 0);
    complete();
}
