// Deterministic instruction count, both targets. No clocks or IPC before
// the final output. Exercise the same image with different launch limits.
#include "../msipkg/output.h"
extern D spend(D n);
void start(void) {
    D loops = private_profile() ? 4300000 : 1200000;
    CHECK(!spend(loops), 11);
    append("loops=");
    number(loops);
    finish(0);
}
