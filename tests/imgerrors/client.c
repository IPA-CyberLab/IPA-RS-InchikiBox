#include "../imgsizes/probe.h"
void start(void) {
    H me = GetCurrentProcess();
    test(me, 2, 1000, 2000);
    test(me, 3, 1000, 2000);
    test(me, ~0u, 1000, 2000);
    test(0, 0, 1000, 2000);
    test(0, 1, 1000, 2000);
    done();
}
