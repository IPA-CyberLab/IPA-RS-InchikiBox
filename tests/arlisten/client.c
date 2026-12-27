#include "../aqopen/api.h"

void start(void) {
    start_server(0);
    get.event = ev();
    outcome(ReadFile(file, data, 5, &size, &get));
    note(size);
    report(&get);
    note(WaitForSingleObject(get.event, 0));
    if (get.status == 259 && CancelIoEx(file, &get))
        CHECK(!WaitForSingleObject(get.event, 1200), 69);
    join_peer(0);
    outcome(DisconnectNamedPipe(file));
    outcome(ReadFile(file, data, 5, &size, &get));
    note(size);
    report(&get);
    drop(get.event);
    close_pair();
}
