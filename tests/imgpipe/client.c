// Characterize one-time changes separately from live endpoint handles.
// Report deltas from the current process only, never absolute host counts.
#include "../imgpath/api.h"
API int CreatePipe(H *, H *, H, U);
static U initial;
static void delta(void) {
    U n = handles();
    note(n >= initial && n - initial < 32 ? n - initial : 0xffffffffu);
}
void start(void) {
    H read[3], write[3];
    initial = handles();
    for (U i = 0; i < 3; i++) {
        CHECK(CreatePipe(read + i, write + i, 0, 0), 1);
        delta();
    }
    for (U i = 0; i < 3; i++) {
        CHECK(CloseHandle(write[i]), 2);
        delta();
        CHECK(CloseHandle(read[i]), 3);
        delta();
    }
    CHECK(CreatePipe(read, write, 0, 0), 4);
    delta();
    CHECK(CloseHandle(*read) && CloseHandle(*write), 5);
    delta();
    done();
}
