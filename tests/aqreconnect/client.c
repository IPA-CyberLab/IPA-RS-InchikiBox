#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    transmit("old", 3);
    CHECK(DisconnectNamedPipe(file), 70);
    drop(peer);
    get.event = ev();
    listen(&get);
    join_peer(0);
    ready(&get);
    put.event = ev();
    pending(&put, data, 5);
    transmit("new", 3);
    ready(&put);
    sent();
    drop(get.event);
    drop(put.event);
    close_pair();
}
