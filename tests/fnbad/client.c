#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    next_change((H)0x4444ull);
    end_watch((H)0x4444ull);
    H e = ev();
    next_change(e);
    drop(e);
    close_watch();
}
