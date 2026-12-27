#include "../qcpost/api.h"
// FILE_SKIP_COMPLETION_PORT_ON_SUCCESS suppresses only synchronous
// successes. A pending request must still generate a completion.
static void submit(U index) {
    put = (Overlap){.offset = index};
    int ok = WriteFile(file, "Q", 1, 0, &put);
    if (ok) {
        CHECK(!GetQueuedCompletionStatus(port, &size, &key, &item, 0) && !item &&
                  GetLastError() == 258,
              70);
    } else {
        CHECK(GetLastError() == 997, 71);
        CHECK(GetQueuedCompletionStatus(port, &size, &key, &item, 1700), 72);
        CHECK(item == &put && key == Key && size == 1, 73);
    }
    report(&put);
    location();
}
void start(void) {
    open_port();
    CHECK(SetFileCompletionNotificationModes(file, 1), 74);
    submit(3);
    note(SetFileCompletionNotificationModes(file, 0));
    submit(2);
    CHECK(SetFileCompletionNotificationModes(file, 1), 75);
    submit(1);
    take(0);
    close_port();
}
