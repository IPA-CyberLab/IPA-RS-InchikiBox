#include "../fxadd/api.h"
void start(void) {
    open_watch();
    CHECK(extended(file, sizeof bytes, Files, 0, 2, 0), 93);
    outcome(CancelIoEx(file, &get));
    inspect_ex(file);
    close_watch();
}
