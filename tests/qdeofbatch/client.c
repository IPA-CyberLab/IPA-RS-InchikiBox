#include "../qcpost/api.h"
void start(void) {
    open_port();
    get.offset = 8;
    int ok = ReadFile(file, data, 1, 0, &get);
    U error = ok ? 0 : GetLastError();
    if (error == 997)
        batch(4, 1500, 0);
    else {
        note(error);
        batch(4, 0, 0);
    }
    report(&get);
    location();
    close_port();
}
