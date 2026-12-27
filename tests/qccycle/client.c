#include "../qcpost/api.h"
void start(void) {
    U hash = 12345;
    for (U j = 0; j < 40; j++) {
        new_port(j % 3);
        for (U i = 0; i < 9; i++)
            post(i + j, Key + i + j, (i & 1) ? &put : &get);
        for (U i = 0; i < 9; i++) {
            CHECK(GetQueuedCompletionStatus(port, &size, &key, &item, 0), 70);
            CHECK(size == i + j && key == Key + i + j && item == ((i & 1) ? &put : &get), 71);
            hash = (hash * 31) ^ size;
        }
        post(0x6789, 0x123, &put);
        drop(port);
    }
    note(hash);
    new_port(1);
    take(0);
    drop(port);
    finish();
}
