#include "../mwempty/api.h"

void start(void) {
    initialize();
    handles[0] = (H)0x12345670ull;
    check_wait(1, 0, PostBit, 0);
    legacy(1, 1, 0, PostBit);
    single_event(0);
    handles[1] = handles[0];
    check_wait(2, 0, PostBit, All);
    check_wait(1, 0, PostBit, 8);
    check_wait(1, 0, PostBit, 0x80000000u);
    snapshot(0);
    snapshot(0x80000000u);
    drop(handles[0]);
    finish();
}
