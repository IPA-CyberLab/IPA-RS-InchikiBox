#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    outcome(SetFileCompletionNotificationModes(file, 2));
    get.event = ev();
    pending(&get, data, 2);
    transmit("AB", 2);
    ready(&get);
    note(WaitForSingleObject(file, 0));
    drop(get.event);
    sent();
    close_pair();
}
