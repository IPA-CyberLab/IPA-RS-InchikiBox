#include "api.h"
void start(void) {
    begin(1);
    CHECK(SetFilePointerEx(file, 13, 0, 0), 50);
    put.offset = 3;
    CHECK(WriteFileEx(file, "AB42", 4, &put, completed), 51);
    note(calls);
    note(SleepEx(0, 0));
    note(calls);
    drain(1);
    note(SleepEx(0, 1));
    result(&put, 0);
    location();
    data[7] = 99;
    receive_at(0, 10);
    note(data[7]);
    result(&get, 1);
    location();
    done();
}
