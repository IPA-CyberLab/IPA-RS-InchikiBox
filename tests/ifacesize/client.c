// Exact output arguments for an interface name reserved for our test.
// Do not enumerate or open devices belonging to the comparison host.
#include "../ifacekeys/properties.h"
typedef U D;
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
static const W path[] = L"\\\\?\\ROOT#INCHIKI#0000#{6C2E6CF4-A9D4-4A2C-80C1-FD74284F64F7}";
static void observe(U code, U n, U type, const B *buffer, U size) {
    if (pos)
        append("/");
    number(code);
    append(",");
    number(n);
    append(",");
    number(type);
    append(",");
    U same = 1;
    for (U i = 0; i < size; i++)
        if (buffer[i] != 0x57)
            same = 0;
    number(same);
}
static void probe(U room) {
    static InterfaceKey list[37];
    static B bytes[37];
    U type = 56, n = room;
    for (U i = 0; i < sizeof list; i++)
        ((B *)list)[i] = 0x57;
    for (U i = 0; i < sizeof bytes; i++)
        bytes[i] = 0x57;
    U rc = CM_Get_Device_Interface_Property_KeysW(path, room ? list : 0, &n, 0);
    observe(rc, n, type, (B *)list, sizeof list);
    n = room;
    rc = CM_Get_Device_Interface_PropertyW(path, &enabled, &type, room ? bytes : 0, &n, 0);
    observe(rc, n, type, bytes, sizeof bytes);
}
void start(void) {
    CHECK(!same_guid(class_id, (const B *)&enabled), 1);
    probe(37);
    probe(1);
    probe(0);
    finish(0);
}
