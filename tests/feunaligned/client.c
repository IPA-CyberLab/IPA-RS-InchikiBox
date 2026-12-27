#include "../fdadd/api.h"
void start(void) {
    open_watch();
    if (watch(file, (unsigned char *)bytes + 2, 128, Files, 0, &get, 0)) {
        add(A);
        note(WaitForSingleObject(get.event, 180));
        report(&get);
        outcome(CancelIoEx(file, &get));
        erase(A);
    }
    report(&get);
    close_watch();
}
