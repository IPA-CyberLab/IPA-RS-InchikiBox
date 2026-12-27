#include "../exwrite/api.h"
void start(void) {
    begin(1);
    H h = mark(0);
    put.event = h;
    CHECK(WriteFileEx(file, "AB", 2, &put, completed), 50);
    drain(1);
    note(put.event == h);
    note(WaitForSingleObject(h, 0));
    CHECK(SetEvent(h), 51);
    get.event = h;
    get.offset = 1;
    CHECK(ReadFileEx(file, data, 1, &get, completed), 52);
    drain(2);
    note(get.event == h);
    note(WaitForSingleObject(h, 0));
    note(data[0]);
    drop(h);
    done();
}
