#include "../ioevent/api.h"
void start(void) {
    begin(1);
    send_at(2, "abc", 3);
    send_at(9, "?", 0);
    location();
    receive_at(2, 0);
    location();
    receive_at(9, 0);
    location();
    done();
}
