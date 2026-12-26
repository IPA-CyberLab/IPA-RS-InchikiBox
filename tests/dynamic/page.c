#define INITIAL 200
#define MARKS "gbje"
#include "../modules/common.h"
API D Ink(D);
static D shared;
int DllMain(H base, D reason, H reserved) {
    if (reason == 0 && reserved)
        mark('!');
    mark("GBJE"[reason]);
    if (!base || (reason && reserved))
        return 0;
    if (reason == 1 || reason == 2) {
        if (value != 201)
            return 0;
        value++;
    }
    return reason != 1 || Ink(0) == 9102;
}
__declspec(dllexport) D Page(D n) {
    D result = value + 1000 * shared;
    value += n;
    shared += n;
    return result;
}
