#include "../ioevent/api.h"
void start(void) {
    CHECK(!nt_open(1, 0xc0100000u, 64), 55);
    info();
    event_round(manual(), 1);
    info();
    done();
}
