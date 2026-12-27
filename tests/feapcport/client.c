#include "../fdadd/api.h"
void start(void) {
    open_watch();
    attach(file, Key);
    int ok = watch(file, bytes, sizeof bytes, Files, 0, &get, complete_watch);
    report(&get);
    if (ok) {
        add(A);
        note(SleepEx(200, 1));
        take(200);
        erase(A);
    }
    close_watch();
}
