#define INITIAL 100
#define MARKS "faid"
#include "../modules/common.h"
static D shared = 9;
int DllMain(H base, D reason, H reserved) {
    if (reason == 0 && reserved)
        mark('!');
    mark("FAID"[reason]);
    if (!base || (reason && reserved))
        return 0;
    if (reason == 1 || reason == 2) {
        if (value != 101)
            return 0;
        value++;
    }
    return 1;
}
__declspec(dllexport) D Ink(D n) {
    D result = value + 1000 * shared;
    value += n;
    shared += n;
    return result;
}
