#include "../qcpost/api.h"
void start(void) {
    new_port(1);
    take(0);
    take(7);
    batch(1, 0, 0);
    batch(3, 5, 1);
    batch(0, 0, 0);
    drop(port);
    port = mark(0);
    take(0);
    batch(1, 0, 0);
    SetLastError(0x1133);
    note(PostQueuedCompletionStatus(port, 1, Key, &get));
    note(GetLastError());
    drop(port);
    finish();
}
