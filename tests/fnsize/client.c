#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    H out = create(B);
    first(Size, 0);
    store_byte(out);
    drop(out);
    sample(h, 700);
    end_watch(h);
    erase(B);
    close_watch();
}
