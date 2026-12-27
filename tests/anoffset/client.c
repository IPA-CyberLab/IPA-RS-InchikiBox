#include "../anwait/api.h"
void start(void) {
    start_pair(0);
    H event = ev();
    prepare();
    Q offset = 8877;
    returned(NtReadFile(file, event, 0, 0, &state, data, 5, &offset, 0));
    note(WaitForSingleObject(event, 0));
    transmit("abcd", 4);
    awaited_pipe(event);
    native_end(event);
}
