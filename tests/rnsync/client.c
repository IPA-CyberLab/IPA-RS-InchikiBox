#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    H job = fork_thread(change_thread, (Q)root);
    observe(root, 0, LastSet, 0, 0);
    join_thread(job);
    complete();
}
