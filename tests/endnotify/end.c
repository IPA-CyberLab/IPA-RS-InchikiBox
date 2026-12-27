#include "../delay/common.h"
static int active;
U Started(void) {
    return active;
}
int DllMain(H instance, U reason, H reserved) {
    if (reason == 1) {
        active = instance && reserved;
        mark('a');
    } else if (!reason && active && reserved) {
        mark('d');
        ExitProcess(83);
    }
    return 1;
}
