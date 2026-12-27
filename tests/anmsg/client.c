#include "../anwait/api.h"
void start(void) {
    start_pair(1);
    H event = ev();
    prepare();

    returned(NtReadFile(file, event, 0, 0, &state, data, 2, 0, 0));
    note(WaitForSingleObject(event, 0));
    transmit("abcd", 4);
    awaited_pipe(event);
    native_end(event);
}
