// Query layout metadata on this thread only. Do not select, load or
// switch the operator's keyboard. Avoid recording the opaque handle.
#include "../keyconvert/api.h"
void start(void) {
    H layout = GetKeyboardLayout(0), list[2] = {(H)1, (H)2};
    char a[10];
    W w[10];
    a[9] = w[9] = 35;
    field(!!layout);
    field(layout == GetKeyboardLayout(GetCurrentThreadId()));
    field((W)(Word)layout);
    field((U)GetKeyboardLayoutList(0, 0));
    field((U)GetKeyboardLayoutList(1, list));
    field(layout == list[0]);
    field(list[1] == (H)2);
    CHECK(GetKeyboardLayoutNameA(a) && GetKeyboardLayoutNameW(w), 2);
    U same = 1;
    for (U i = 0; i < 8; i++) {
        field(w[i]);
        if (w[i] != (B)a[i])
            same = 0;
    }
    field(same);
    field(!a[8] && !w[8]);
    field(a[9] == 35 && w[9] == 35);
    for (U i = 0; i <= 2; i++)
        field(GetKeyboardType(i));
    finish(0);
}
