// Record the actual output word for a synthetic, unregistered product.
#include "../msimanagedinit/api.h"
static void examine(D wide, D seed) {
    char id[39];
    narrow(id, unseen);
    D out[3] = {0x12345678, seed, 0x87654321};
    D result = wide ? MsiIsProductElevatedW(unseen, out + 1) : MsiIsProductElevatedA(id, out + 1);
    CHECK(out[0] == 0x12345678 && out[2] == 0x87654321, 1);
    if (pos)
        append(",");
    number(result);
    append(",");
    number(out[1]);
}
void start(void) {
    for (D wide = 0; wide < 2; wide++) {
        examine(wide, 0);
        examine(wide, 1);
        examine(wide, 0x92345678);
    }
    finish(0);
}
