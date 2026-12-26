#define INITIAL 400
#define MARKS "mnpq"
#include "../modules/common.h"
API D Ink(D);
int DllMain(H base, D reason, H reserved) {
    CHECK(base && !reserved, 91);
    mark("MNPQ"[reason]);
    if (reason == 1)
        CHECK(Ink(4) == 9102 && value == 401, 92);
    return reason != 1;
}
__declspec(dllexport) D Unused(D n) {
    return n;
}
