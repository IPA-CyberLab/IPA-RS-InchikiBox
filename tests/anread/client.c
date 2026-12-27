#include "../anwait/api.h"
void start(void) {
    start_pair(0);
    H event = ev();
    prepare();
    transmit("XYZ", 3);
    SetLastError(0xaabb);
    returned(NtReadFile(file, event, 0, 0, &state, data, 5, 0, 0));
    awaited_pipe(event);
    native_end(event);
}
