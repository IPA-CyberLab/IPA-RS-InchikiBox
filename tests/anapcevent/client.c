#include "../anwait/api.h"
void start(void) {
    start_pair(0);
    H event = ev();
    prepare();
    returned(NtReadFile(file, event, complete_native, &get, &state, data, 5, 0, 0));
    note(calls);
    transmit("tick", 4);
    note(SleepEx(1200, 1));
    note(calls);
    state_record();
    if (event)
        note(WaitForSingleObject(event, 0));
    native_end(event);
}
