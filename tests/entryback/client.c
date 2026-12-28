// A raw PE entry with no CRT and no call to ExitProcess on success.
#include "../msipkg/output.h"
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API void Sleep(D);
static D worker(void *arg) {
    Sleep(60);
    D written = 0;
    CHECK(!arg && WriteFile(GetStdHandle(-11), "worker", 6, &written, 0) && written == 6, 1);
    return 61;
}
D start(void) {
    if (private_profile()) {
        Q thread = CreateThread(0, 0, worker, 0, 0, 0);
        CHECK(thread && CloseHandle(thread), 2);
    }
    return 73;
}
