#include "../qcpost/api.h"
void start(void) {
    open_port();
    H event = mark(0);
    CHECK(SetFileCompletionNotificationModes(file, 2), 70);
    issued(WriteFile(file, "ABC", 3, 0, &put));
    got(&put);
    note(WaitForSingleObject(file, 0));
    get.event = event;
    issued(ReadFile(file, data, 3, 0, &get));
    got(&get);
    note(WaitForSingleObject(file, 0));
    note(WaitForSingleObject(event, 0));
    note(data[0]);
    drop(event);
    close_port();
}
