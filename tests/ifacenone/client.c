// The reference machine is queried only for our nonexistent interface.
// Do not enumerate or open any of its actual devices.
#include "../ifacekeys/properties.h"
typedef U D;
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
static void result(U code, const U *n, const U *type) {
    if (pos)
        append("/");
    number(code);
    append(",");
    number(*n == 37);
    append(",");
    number(*type == 56);
}
static void probe(H set, Entry *entry) {
    U n = 37, type = 56;
    int ok = SetupDiGetDeviceInterfacePropertyKeys(set, entry, 0, 0, &n, 0);
    result(ok ? 0 : GetLastError(), &n, &type);
    n = 37;
    ok = SetupDiGetDeviceInterfacePropertyW(set, entry, &enabled, &type, 0, 0, &n, 0);
    result(ok ? 0 : GetLastError(), &n, &type);
}
void start(void) {
    H set = SetupDiCreateDeviceInfoList(class_id, 0);
    B out[16];
    CHECK(set && set != (H)-1 && SetupDiGetDeviceInfoListClass(set, out) &&
              same_guid(class_id, out),
          1);
    Entry entry = {.size = 32};
    probe(set, &entry);
    entry.size = 0;
    probe(set, &entry);
    CHECK(SetupDiDestroyDeviceInfoList(set), 2);
    static const W path[] = L"\\\\?\\ROOT#INCHIKI#0000#{6C2E6CF4-A9D4-4A2C-80C1-FD74284F64F7}";
    static InterfaceKey list[37];
    static B data[37];
    U type = 56, n = 37;
    U rc = CM_Get_Device_Interface_Property_KeysW(path, list, &n, 0);
    result(rc, &n, &type);
    n = 37;
    rc = CM_Get_Device_Interface_PropertyW(path, &enabled, &type, data, &n, 0);
    result(rc, &n, &type);
    finish(0);
}
