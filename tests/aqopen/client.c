#include "../aqopen/api.h"
void start(void) {
    start_server(0);
    get.event = ev();
    CHECK(SetEvent(get.event), 70);
    listen(&get);
    observe(&get);
    join_peer(0);
    ready(&get);
    note(WaitForSingleObject(get.event, 0));
    drop(get.event);
    close_pair();
}
