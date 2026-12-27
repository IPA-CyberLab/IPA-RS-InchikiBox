#include "../aqopen/api.h"
void start(void) {
    start_server(0);
    join_peer(1);
    get.event = ev();
    put.event = ev();
    issued(ReadFile(peer, data, 8, 0, &get));
    inspect(peer, &get, 0, 0);
    issued(WriteFile(file, "peer", 4, 0, &put));
    ready(&put);
    inspect(peer, &get, 1200, 0);
    sent();
    CHECK(ResetEvent(put.event), 70);
    CHECK(ResetEvent(get.event), 71);
    issued(WriteFile(peer, "home", 4, 0, &put));
    inspect(peer, &put, 1200, 0);
    issued(ReadFile(file, data, 8, 0, &get));
    ready(&get);
    sent();
    drop(get.event);
    drop(put.event);
    close_pair();
}
