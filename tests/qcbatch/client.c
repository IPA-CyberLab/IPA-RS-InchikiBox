#include "../qcpost/api.h"
void start(void) {
    new_port(2);
    post(3, Key, Marker);
    post(0, ~Key, &put);
    post(0x76543210, 0, &get);
    post(4, Key + 1, 0);
    post(5, 0xff, &get);
    CHECK(batch(3, 0, 0), 70);
    CHECK(batch(4, 80, 1), 71);
    batch(4, 0, 0);
    drop(port);
    finish();
}
