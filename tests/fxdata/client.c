#include "../fxadd/api.h"
void start(void) {
    open_watch();
    H w = create(A);
    store_byte(w);
    drop(w);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Files, 0, 2, 0), 93);
    move(A, B);
    inspect_ex(file);
    erase(B);
    close_watch();
}
