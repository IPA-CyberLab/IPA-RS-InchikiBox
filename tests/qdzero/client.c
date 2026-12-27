#include "../qcpost/api.h"
// Always collect the packet before inspecting a completed status. Either
// an inline success or an initial ERROR_IO_PENDING is a valid submission.
void start(void) {
    open_port();
    put.offset = 6;
    issued(WriteFile(file, "-", 0, 0, &put));
    got(&put);
    result(&put, 1);
    issued(ReadFile(file, data, 0, 0, &get));
    got(&get);
    result(&get, 1);
    location();
    take(0);
    close_port();
}
