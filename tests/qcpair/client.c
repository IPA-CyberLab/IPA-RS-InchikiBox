#include "../qcpost/api.h"
void start(void) {
    begin(1);
    new_port(1);
    attach(file, Key);
    H second = opened(0xc0000000u, 3, 1);
    attach(second, ~Key);
    issued(WriteFile(file, "ABC", 3, 0, &put));
    got(&put);
    issued(ReadFile(second, data, 3, 0, &get));
    got(&get);
    note(data[0]);
    note(data[2]);
    post(123, 0, &put);
    drop(second);
    CHECK(take(0), 70);
    take(0);
    close_port();
}
