#include "../exwrite/api.h"
void start(void) {
    begin(1);
    H event = CreateEventW(0, 1, 0, 0);
    CHECK(event, 50);
    put.event = get.event = event;
    put.offset = 4;
    issued(WriteFile(file, "qwer", 4, 0, &put));
    result(&put, 0);
    note(WaitForSingleObject(event, 0));
    location();
    CHECK(ResetEvent(event), 51);
    get.offset = 5;
    issued(ReadFile(file, data, 7, 0, &get));
    result(&get, 1);
    note(WaitForSingleObject(event, 0));
    for (U i = 0; i < 4; i++)
        note(data[i]);
    location();
    drop(event);
    done();
}
