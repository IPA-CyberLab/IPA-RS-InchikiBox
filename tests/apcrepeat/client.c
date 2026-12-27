#include "../apcqueue/api.h"
static volatile U total;
static void again(Q n) {
    total += (U)n;
    if (n > 1)
        queue(GetCurrentThread(), again, n - 1);
}
void start(void) {
    queue(GetCurrentThread(), again, 256);
    note(SleepEx(0, 1));
    note(total);
    note(SleepEx(0, 1));
    note(total);
    finish();
}
