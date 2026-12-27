#include "../aqopen/api.h"
void start(void) {
    start_server(0);
    attach(file, Key);
    outcome(ConnectNamedPipe(file, &get));
    report(&get);
    take(0);
    join_peer(0);
    got(&get);
    transmit("x", 1);
    issued(ReadFile(file, data, 1, 0, &put));
    got(&put);
    sent();
    drop(port);
    close_pair();
}
