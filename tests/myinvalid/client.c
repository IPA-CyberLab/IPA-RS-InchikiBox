#include "../mwempty/api.h"

void start(void) {
    initialize();
    handles[0] = (H)0x12345670ull;
    posted();
    check_wait(1, 0, PostBit, 0);
    check_wait(1, 0, PostBit, All);
    check_wait(1, 0, PostBit, Available);
    legacy(1, 0, 0, PostBit);
    peek(1);
    finish();
}
