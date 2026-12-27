#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    join_thread(fork_thread(watch_thread, LastSet | Independent));
    sample(signal, 0);
    write_value(root, 12);
    sample(signal, 500);
    complete();
}
