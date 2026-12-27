#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    nest();
    h = watch_at(SUB, 0, Files);
    CHECK(h != Invalid, 96);
    int ok = MoveFileExW(SUB, B, 0);
    outcome(ok);
    if (ok) {
        sample(h, 0);
        add(B u"\\本");
        sample(h, 700);
        end_watch(h);
        erase(B u"\\本");
        CHECK(RemoveDirectoryW(B), 97);
    } else {
        end_watch(h);
        tidy();
    }
    close_watch();
}
