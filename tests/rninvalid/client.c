#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    H job = fork_thread(change_thread, (Q)root);
    observe(root, 0, LastSet, 0, 1);
    observe(root, 0, LastSet, (H)0x40004444ull, 1);
    join_thread(job);
    complete();
}
