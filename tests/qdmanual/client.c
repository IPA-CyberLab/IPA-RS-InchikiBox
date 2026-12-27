#include "../qcpost/api.h"
void start(void) {
    new_port(0);
    put = (Overlap){.status = 259, .bytes = 0x4499, .offset = 50, .upper = 1};
    post(233, ~Key, &put);
    CHECK(take(0), 70);
    report(&put);
    post(0, Key, &put);
    CHECK(batch(2, 0, 0), 71);
    report(&put);
    drop(port);
    finish();
}
