#include "../fdadd/api.h"
void start(void) {
    open_watch();
    nest();
    listen_for(Dirs, 1);
    move(SUB, OLD);
    inspect_changes();
    CHECK(RemoveDirectoryW(OLD), 72);
    close_watch();
}
