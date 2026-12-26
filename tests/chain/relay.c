// A TLS slot distinct from the one in the statically imported DLL.
#define INITIAL 200
#define MARKS "gbje"
#include "../modules/common.h"
API D Advance(D);
int DllMain(H module, D reason, H reserved) {
    mark("GBJE"[reason]);
    if (!module || (reason <= 1) != !!reserved)
        return 0;
    if (reason == 1 || reason == 2) {
        if (value != 201 || Advance(0) != 102)
            return 0;
        value++;
    }
    return 1;
}
D LocalAdvance(D step) {
    D previous = value;
    value += step;
    return 1000 * previous + Advance(step);
}
D OrdinalOnly(D extra) {
    return value + extra;
}
