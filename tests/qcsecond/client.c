#include "../qcpost/api.h"
void start(void) {
    new_port(1);
    H first = port;
    post(123, Key, &get);
    new_port(2);
    post(888, ~Key, &put);
    H second = port;
    CHECK(take(0), 70);
    take(0);
    port = first;
    CHECK(take(0), 71);
    post(202, Key, Marker);
    port = second;
    take(0);
    drop(second);
    port = first;
    CHECK(take(0), 72);
    drop(first);
    finish();
}
