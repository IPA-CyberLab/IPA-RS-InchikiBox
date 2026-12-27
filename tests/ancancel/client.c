#include "../anwait/api.h"
void start(void) {
    start_pair(0);
    H event = ev();
    prepare();

    returned(NtReadFile(file, event, 0, 0, &state, data, 5, 0, 0));
    note(WaitForSingleObject(event, 0));
    outcome(CancelIo(file));
    awaited_pipe(event);
    native_end(event);
}
