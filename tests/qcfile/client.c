#include "../qcpost/api.h"
void start(void) {
    open_port();
    roundtrip();
    take(0);
    put = (Overlap){.offset = 1};
    issued(WriteFile(file, "12", 2, 0, &put));
    CHECK(batch(2, 1700, 0), 70);
    report(&put);
    note(WaitForSingleObject(file, 0));
    close_port();
}
