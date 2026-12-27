#include "../fdadd/api.h"
void start(void) {
    open_watch();
    nest();
    H old = dir(SUB, 1);
    put.event = ev();
    CHECK(watch(old, other, sizeof other, Files, 0, &put, 0), 92);
    listen_for(Dirs, 0);
    int ok = MoveFileExW(SUB, B, 0);
    outcome(ok);
    if (ok) {
        inspect_changes();
        add(B u"\\金");
        seen(old, &put, other);
        erase(B u"\\金");
        drop(old);
        CHECK(RemoveDirectoryW(B), 93);
    } else {
        drop(old);
        tidy();
        inspect_changes();
    }
    close_watch();
}
