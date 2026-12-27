#include "../ioevent/api.h"
void start(void) {
    begin(1);
    event_round(0, 0);
    done();
}
