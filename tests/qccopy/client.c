#include "../qcpost/api.h"
void start(void) {
    open_port();
    H me = GetCurrentProcess(), copy;
    CHECK(DuplicateHandle(me, file, me, &copy, 0, 0, 2), 70);
    drop(file);
    file = copy;
    roundtrip();
    if (DuplicateHandle(me, port, me, &copy, 0, 0, 2)) {
        note(1);
        post(77, ~Key, &put);
        drop(port);
        port = copy;
        CHECK(take(0), 71);
    } else {
        note(0);
        note(GetLastError());
    }
    close_port();
}
