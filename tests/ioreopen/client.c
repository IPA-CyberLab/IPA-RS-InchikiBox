#include "../ioevent/api.h"
void start(void) {
    begin(0);
    drop(file);
    if (!nt_open(0, 3, 64)) {
        info();
        event_round(manual(), 0);
        drop(file);
    }
    CHECK(!nt_open(0, 0xc0100000u, 0), 56);
    info();
    event_round(manual(), 0);
    done();
}
