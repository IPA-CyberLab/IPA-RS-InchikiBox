#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    join_thread(fork_thread(watch_thread, LastSet));
    sample(signal, 500);
    reset(signal);
    write_value(root, 12);
    sample(signal, 100);
    complete();
}
