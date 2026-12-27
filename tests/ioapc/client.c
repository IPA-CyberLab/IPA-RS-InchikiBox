#include "../ioevent/api.h"
void start(void) {
    begin(1);
    event_round(manual(), 1);
    done();
}
