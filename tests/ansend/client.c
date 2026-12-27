#include "../anwait/api.h"
void start(void) {
    start_pair(0);
    H event = ev();
    prepare();
    returned(NtWriteFile(file, event, 0, 0, &state, "5678", 4, 0, 0));
    awaited_pipe(event);
    if (state.status == 0) {
        U n;
        CHECK(ReadFile(peer, data, 4, &n, 0), 70);
        note(n);
    }
    native_end(event);
}
