#include "../fxadd/api.h"
void start(void) {
    open_watch();
    drop(get.event);
    get.event = 0;
    attach(file, Key);
    CHECK(extended(file, sizeof bytes, Files, 0, 2, 0), 93);
    add(B);
    expected = identity(B);
    take(1500);
    report(&get);
    if (item == &get)
        changes_ex(bytes, size);
    erase(B);
    close_watch();
}
