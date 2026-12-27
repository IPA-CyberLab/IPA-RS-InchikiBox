#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);
    outcome(SetFileCompletionNotificationModes(file, 1));
    pending(&get, data, 5);
    transmit("abc", 3);
    take(1200);
    observe(&get);
    sent();
    drop(port);
    close_pair();
}
