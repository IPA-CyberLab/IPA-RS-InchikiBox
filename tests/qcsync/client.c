#include "../qcpost/api.h"
void start(void) {
    begin(0);
    new_port(1);
    SetLastError(0x6789);
    H result = CreateIoCompletionPort(file, port, Key, 0);
    note(!!result);
    if (!result)
        note(GetLastError());
    U n;
    CHECK(WriteFile(file, "abc", 3, &n, 0), 70);
    note(n);
    take(0);
    location();
    close_port();
}
