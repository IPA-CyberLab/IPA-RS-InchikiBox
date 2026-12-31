// Inspect only bytes written into our own prefilled MIB_IPINTERFACE_ROW.
// Pin positions, not just counts. No interface or address is consulted.
#include "../pathslots/output.h"
#include "../ipfamily/row.h"
static struct {
    Q front;
    FamilyRow entry;
    Q end;
} test;
static void probe(unsigned char fill) {
    test.front = test.end = 0x24fba99;
    unsigned char *bytes = (unsigned char *)&test.entry;
    for (D i = 0; i < sizeof test.entry; ++i)
        bytes[i] = fill;
    InitializeIpInterfaceEntry(&test.entry);
    CHECK(test.front == test.end && test.front == 0x24fba99, 1);
    if (pos)
        append("/");
    number(sizeof test.entry);
    append(",");
    for (D i = 0; i < sizeof test.entry; ++i)
        append(bytes[i] == 0 ? "0" : bytes[i] == 255 ? "f" : bytes[i] == fill ? "u" : "x");
}
void start(void) {
    probe(0x53);
    probe(0xa5);
    finish(0);
}
