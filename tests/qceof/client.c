#include "../qcpost/api.h"
void start(void) {
    open_port();
    get.offset = 2;
    data[0] = 0x56;
    int ok = ReadFile(file, data, 1, 0, &get);
    U err = ok ? 0 : GetLastError();
    if (err == 997) {
        CHECK(!take(1700) && item == &get, 70);
    } else {
        note(err);
        take(0);
    }
    note(data[0]);
    report(&get);
    location();
    close_port();
}
