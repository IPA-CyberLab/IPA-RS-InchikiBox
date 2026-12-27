#include "../qcpost/api.h"
static void retry(H h, H existing) {
    SetLastError(0x2323);
    H result = CreateIoCompletionPort(h, existing, ~Key, 0);
    note(result != 0);
    if (!result)
        note(GetLastError());
    else if (result != existing)
        drop(result);
}
void start(void) {
    open_port();
    H first = port;
    retry(file, port);
    retry(file, 0);
    retry((H)~0ull, port);
    new_port(1);
    H second = port;
    retry(file, second);
    port = first;
    roundtrip();
    drop(second);
    close_port();
}
