#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    H job = fork_thread(change_thread, (Q)root);
    observe(root, 0, LastSet, signal, 0);
    join_thread(job);
    sample(signal, 0);
    complete();
}
