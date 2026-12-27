#include "../anwait/api.h"
void start(void) {
    start_server(0);
    H event = ev();
    prepare();
    returned(NtReadFile(file, event, 0, 0, &state, data, 4, 0, 0));
    note(WaitForSingleObject(event, 0));
    outcome(CancelIo(file));
    native_end(event);
}
