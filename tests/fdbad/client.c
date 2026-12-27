#include "../fdadd/api.h"
void start(void) {
    open_watch();
    watch((H)0x345678ull, bytes, sizeof bytes, Files, 0, &get, 0);
    report(&get);
    H handle = CreateFileW(A, 0x80000000u, 7, 0, 1, 0x40000080u, 0);
    CHECK(handle != (H)~0ull, 79);
    watch(handle, bytes, sizeof bytes, Files, 0, &get, 0);
    report(&get);
    drop(handle);
    erase(A);
    close_watch();
}
