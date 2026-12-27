#include "../qcpost/api.h"
void start(void) {
    open_port();
    H event = mark(0);
    put.event = event;
    issued(WriteFile(file, "qrst", 4, 0, &put));
    got(&put);
    note(WaitForSingleObject(event, 0));
    get.event = (H)((Q)event | 1);
    get.offset = 1;
    issued(ReadFile(file, data, 3, 0, &get));
    CHECK(WaitForSingleObject(event, 1500) == 0, 70);
    report(&get);
    note(get.event == (H)((Q)event | 1));
    take(0);
    note(data[1]);
    note(WaitForSingleObject(file, 0));
    drop(event);
    close_port();
}
