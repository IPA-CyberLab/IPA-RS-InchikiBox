#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    try_change(A, Files);
    add(A);
    try_change(A, Files);
    try_change(DEEP, Files);
    erase(A);
    close_watch();
}
