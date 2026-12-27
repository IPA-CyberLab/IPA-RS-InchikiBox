#include "../qcpost/api.h"
void start(void) {
    new_port(0);
    post(0x81230000u, Key, &put);
    post(0, 0, 0);
    post(~0u, ~Key, &get);
    post(13, 0xface, Marker);
    for (U i = 0; i < 4; i++)
        CHECK(take(0), 70);
    take(0);
    drop(port);
    finish();
}
