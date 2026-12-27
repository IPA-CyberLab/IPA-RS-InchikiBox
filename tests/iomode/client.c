#include "../ioevent/api.h"
void start(void) {
    begin(0);
    info();
    drop(file);
    file = opened(0xc0000000u, 3, 1);
    info();
    CHECK(SetFilePointerEx(file, 34, 0, 0), 54);
    info();
    send_at(2, "x", 1);
    info();
    done();
}
