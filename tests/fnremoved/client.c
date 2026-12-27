#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    nest();
    h = watch_at(SUB, 0, Files);
    CHECK(h != Invalid, 96);
    int ok = RemoveDirectoryW(SUB);
    outcome(ok);
    if (ok)
        sample(h, 300);
    end_watch(h);
    if (!ok)
        tidy();
    close_watch();
}
