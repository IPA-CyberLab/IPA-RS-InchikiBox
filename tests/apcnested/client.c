#include "../apcqueue/api.h"
static void recursive(Q n) {
    note(20 + (U)n);
    if (n) {
        queue(GetCurrentThread(), recursive, n - 1);
        note(SleepEx(0, 1));
    }
    note(30 + (U)n);
}
static void outer(Q n) {
    note((U)n);
    same(4);
    note(SleepEx(0, 0));
    note(SleepEx(0, 1));
    note(5);
    same(6);
}
void start(void) {
    queue(GetCurrentThread(), outer, 2);
    same(3);
    note(1);
    note(SleepEx(0, 1));
    note(SleepEx(0, 1));
    queue(GetCurrentThread(), recursive, 4);
    note(SleepEx(1, 1));
    finish();
}
