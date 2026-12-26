#define INITIAL 100
#define MARKS "faid"
#include "common.h"
int DllMain(H module, D reason, H reserved) {
    mark("FAID"[reason]);
    if (!module || (reason <= 1) != !!reserved)
        return 0;
    if (reason == 1 || reason == 2) {
        if (value != 101)
            return 0;
        value++;
    }
    return 1;
}
__declspec(dllexport) D Advance(D delta) {
    D saved = value;
    value += delta;
    return saved;
}
