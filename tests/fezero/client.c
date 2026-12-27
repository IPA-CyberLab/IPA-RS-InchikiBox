#include "../fdadd/api.h"
void start(void) {
    open_watch();
    if (watch(file, bytes, 0, Files, 0, &get, 0)) {
        add(B);
        inspect_changes();
        erase(B);
    }
    report(&get);
    close_watch();
}
