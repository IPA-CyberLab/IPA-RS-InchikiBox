#include "../exwrite/api.h"
void start(void) {
    begin(1);
    send_at(0, "ABCDE", 5);
    location();
    CHECK(SetFilePointerEx(file, 1, 0, 0), 50);
    put = (Overlap){.offset = ~0u, .upper = ~0u};
    CHECK(WriteFileEx(file, "zy", 2, &put, completed), 51);
    drain(2);
    location();
    send_at(2, "00", 2);
    location();
    receive_at(0, 7);
    location();
    done();
}
