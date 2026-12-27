#include "../aqopen/api.h"
void start(void) {
    start_server(0);
    get.event = ev();
    listen(&get);
    outcome(CancelIoEx(file, &get));
    ready(&get);
    outcome(CancelIoEx(file, 0));
    drop(get.event);
    close_pair();
}
