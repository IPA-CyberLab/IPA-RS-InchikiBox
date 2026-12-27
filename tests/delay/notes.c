#include "common.h"
// The counter must survive subsequent calls but reset on a fresh load.
static Q total = 5;
int DllMain(H self, U reason, H reserved) {
    if (reason == 1 || reason == 0) {
        if (!self || reserved)
            ExitProcess(41);
        mark(reason ? 'A' : 'D');
    }
    return 1;
}
Q Store(Q a, Q b, Q c, Q d, Q e, Q f, Q g, Q h) {
    total += a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h;
    return total;
}
Q ReadBack(void) {
    return total;
}
double Mix(double a, double b, double c, double d, double e) {
    return a + b + c + d + e;
}
