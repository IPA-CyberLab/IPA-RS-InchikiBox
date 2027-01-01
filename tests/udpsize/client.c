// Reference-safe: null table, only status and whether the size changed.
// Never obtain a listener, owner, address, port, or even a row count.
#include "../pathslots/output.h"
API D GetExtendedUdpTable(void *, D *, int, D, D, D);
static void fields(D family, D kind, D reserved) {
    D size = 0;
    D status = GetExtendedUdpTable(0, &size, 1, family, kind, reserved);
    if (pos)
        append(",");
    number(status);
    append(",");
    number(size != 0);
}
void start(void) {
    const D family[] = {2, 23, 0, 7, 0x10002, 0x10017};
    for (D i = 0; i < 6; ++i) {
        fields(family[i], 0, 0);
        fields(family[i], 1, 0);
        fields(family[i], 3, 0);
    }
    fields(2, 0, 1);
    fields(23, 1, 1);
    finish(0);
}
