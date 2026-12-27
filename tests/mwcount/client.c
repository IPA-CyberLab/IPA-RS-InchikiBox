#include "../mwempty/api.h"
void start(void) {
    initialize();
    H list[64], me = GetCurrentProcess();
    list[0] = ev();
    CHECK(SetEvent(list[0]), 87);
    for (U i = 1; i < 64; i++)
        CHECK(DuplicateHandle(me, list[0], me, &list[i], 0, 0, 2), 88);
    SetLastError(0x2323);
    mark_result(MsgWaitForMultipleObjectsEx(63, list, 0, PostBit, 0));
    SetLastError(0x2323);
    mark_result(MsgWaitForMultipleObjectsEx(64, list, 0, PostBit, 0));
    for (U i = 0; i < 64; i++)
        drop(list[i]);
    finish();
}
