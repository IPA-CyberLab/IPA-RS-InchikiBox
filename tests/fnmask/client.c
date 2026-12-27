#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    try_change(ROOT, 0);
    try_change(ROOT, 0x80000000u);
    try_change(ROOT, Files | Dirs);
    close_watch();
}
