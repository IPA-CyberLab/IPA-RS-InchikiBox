#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    nest();
    first(Files, 1);
    H flat = watch_at(ROOT, 0, Files);
    CHECK(flat != Invalid, 92);
    add(DEEP);
    sample(h, 700);
    sample(flat, 0);
    add(A);
    sample(flat, 700);
    end_watch(h);
    end_watch(flat);
    erase(A);
    erase(DEEP);
    tidy();
    close_watch();
}
