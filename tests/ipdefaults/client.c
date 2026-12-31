// The reference path uses only the loopback interface. Return no actual
// addresses, names, identifiers, network parameters or counters.
#include "../pathslots/output.h"
#include "../ipfamily/row.h"
API D GetBestInterface(D, D *);
static struct {
    Q front;
    FamilyRow item;
    Q back;
} box;
static void field(D n) {
    append(",");
    number(n);
}
static void initialize(unsigned char fill) {
    if (pos)
        append("/");
    box.front = box.back = 0xba45123ULL;
    unsigned char *p = (unsigned char *)&box.item;
    for (D i = 0; i < sizeof box.item; ++i)
        p[i] = fill;
    InitializeIpInterfaceEntry(&box.item);
    number(box.front == 0xba45123 && box.front == box.back);
    // Count initialized zero bytes, all ones, untouched bytes and others.
    D zero = 0, ones = 0, kept = 0;
    for (D i = 0; i < sizeof box.item; ++i) {
        zero += !p[i];
        ones += p[i] == 255;
        kept += p[i] == fill;
    }
    field(zero);
    field(ones);
    field(kept);
    field(sizeof box.item - zero - ones - kept);
    field(!box.item.family && !box.item.luid && !box.item.index);
}
static void observe(W family, D index) {
    FamilyRow *r = &box.item;
    InitializeIpInterfaceEntry(r);
    r->family = family;
    r->index = index;
    D code = GetIpInterfaceEntry(r);
    append("/");
    number(code);
    field(!code && r->family == family && r->index == index && r->luid);
    field(!code && r->mtu && r->connected);
    field(!code && !r->advertising && !r->forwarding);
    Q luid = r->luid;
    InitializeIpInterfaceEntry(r);
    r->family = family;
    r->luid = luid;
    field(!code && !GetIpInterfaceEntry(r) && r->luid == luid && r->index == index);
    field(box.front == 0xba45123 && box.front == box.back);
}
void start(void) {
    D index = 0;
    CHECK(!GetBestInterface(0x0100007f, &index) && index, 1);
    initialize(0xa5);
    initialize(0x53);
    observe(2, index);
    observe(23, index);
    finish(0);
}
