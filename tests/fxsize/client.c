#include "../fxadd/api.h"
void start(void) {
    open_watch();
    H dst = create(OLD);
    expected = file_id(dst);
    CHECK(extended(file, sizeof bytes, Size, 0, 2, 0), 93);
    store_byte(dst);
    drop(dst);
    inspect_ex(file);
    erase(OLD);
    close_watch();
}
