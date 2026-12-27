#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    pending(&get, data, 4);
    note(WaitForSingleObject(file, 0));
    transmit("xyz", 3);
    ready(&get);
    note(WaitForSingleObject(file, 0));
    sent();
    close_pair();
}
