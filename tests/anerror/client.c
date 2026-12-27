#include "../anwait/api.h"
void start(void) {
    start_pair(0);
    H event = ev();
    prepare();
    drop(peer);
    peer = 0;
    SetLastError(0xaabb);
    returned(NtReadFile(file, event, 0, 0, &state, data, 4, 0, 0));
    note(WaitForSingleObject(event, 0));
    native_end(event);
}
