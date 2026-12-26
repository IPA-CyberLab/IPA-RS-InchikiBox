#include "../localeid/api.h"
static void bynumber(U id, int cap, U flags) {
    reset();
    record(LCIDToLocaleName(id, data.w, cap, flags), 4);
}
void start(void) {
    bynumber(Japanese, 85, 0);
    bynumber(Japanese, 6, 0);
    bynumber(Japanese, 5, 0);
    bynumber(Japanese, 0, 0);
    bynumber(Japanese, 85, 1);
    bynumber(0x11, 85, 0);
    bynumber(0x11, 85, Neutral);
    bynumber(US, 85, 0);
    bynumber(9, 85, 0);
    bynumber(9, 85, Neutral);
    bynumber(0x7f, 85, 0);
    bynumber(0xffff, 85, 0);
    bynumber(0xffff, 0, 0);
    bynumber(0x1000, 85, 0);
    bynumber(Japanese, 85, Neutral);
    done();
}
