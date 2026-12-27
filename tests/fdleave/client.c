#include "../fdadd/api.h"
void start(void) {
    open_watch();
    add(A);
    listen_for(Files, 0);
    move(A, OUTSIDE);
    inspect_changes();
    listen_for(Files, 0);
    move(OUTSIDE, B);
    inspect_changes();
    erase(B);
    close_watch();
}
