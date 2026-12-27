#include "../exwrite/api.h"
void start(void) {
    begin(0);
    U got;
    H event = mark(0);
    put.event = get.event = event;
    put.offset = 3;
    CHECK(WriteFile(file, "abc", 3, &got, &put), 50);
    note(got);
    report(&put);
    note(WaitForSingleObject(event, 0));
    location();
    get.offset = 2;
    CHECK(ReadFile(file, data, 3, &got, &get), 51);
    note(got);
    report(&get);
    note(WaitForSingleObject(event, 0));
    for (U i = 0; i < 3; i++)
        note(data[i]);
    location();
    drop(event);
    done();
}
