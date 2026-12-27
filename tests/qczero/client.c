#include "../qcpost/api.h"
void start(void) {
    open_port();
    put.offset = 6;
    issued(WriteFile(file, "-", 0, 0, &put));
    result(&put, 0);
    take(0);
    issued(ReadFile(file, data, 0, 0, &get));
    result(&get, 1);
    take(0);
    location();
    close_port();
}
