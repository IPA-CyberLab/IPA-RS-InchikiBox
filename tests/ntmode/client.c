// Isolate changes to the file signal after rejection of an asynchronous
// completion mode on a synchronous open. Use no completion port.
#include "../ntcursor/position.h"
API int SetFileCompletionNotificationModes(H, Byte);
static void reset(H f) {
    CHECK(!SetFileCompletionNotificationModes(f, 1) && GetLastError() == 87, 16);
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 15);
    reset(b);
    sample(b, 0, 2, 1, 1);
    reset(b);
    sample(b, 0, 2, 1, 1);
    sample(b, e, 2, 1, 0);
    sample(b, e, 11, 1, 0);
    sample(b, e, 11, 1, 1);
    reset(b);
    sample(b, e, 2, 1, 1);
    sample(b, e, 2, 0, 0);
    reset(b);
    sample(b, e, 2, 0, 1);
    sample(b, 0, 2, 1, 0);
    reset(a);
    sample(a, e, 2, 1, 0);
    sample(a, 0, 12, 1, 0);
    close_all(a, b, e);
}
