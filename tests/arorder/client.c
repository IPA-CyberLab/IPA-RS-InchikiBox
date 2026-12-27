#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    CHECK(ReadFileEx(file, data, 1, &get, completed), 60);
    CHECK(ReadFileEx(file, data + 1, 1, &put, completed), 61);
    CHECK(CancelIoEx(file, &get), 62);
    drain(1);
    CHECK(ReadFileEx(file, data + 2, 1, &get, completed), 63);
    transmit("12", 2);
    drain(3);
    sent();
    close_pair();
}
