// Only empty, process-private information sets. The comparison client
// neither enumerates the machine nor opens an actual device.
#include "../setupdev/api.h"
#include "../devkeys/values.h"
typedef U D;
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
API int SetupDiGetDevicePropertyKeys(H, Entry *, Property *, U, U *, U);
API int SetupDiGetDevicePropertyW(H, Entry *, const Property *, U *, B *, U, U *, U);
static void result(int ok, const U *size, const U *kind) {
    U status = ok ? 0 : GetLastError();
    if (pos)
        append("/");
    number(status);
    append(",");
    number(*size == 37);
    append(",");
    number(*kind == 56);
}
static void probe(H set, Entry *empty) {
    U size = 37, kind = 56;
    result(SetupDiGetDevicePropertyKeys(set, empty, 0, 0, &size, 0), &size, &kind);
    size = 37;
    result(SetupDiGetDevicePropertyW(set, empty, &bus[0].key, &kind, 0, 0, &size, 0), &size, &kind);
}
void start(void) {
    H set = SetupDiCreateDeviceInfoList(class_id, 0);
    CHECK(set && set != (H)-1, 1);
    B guid[16];
    CHECK(SetupDiGetDeviceInfoListClass(set, guid) && same_guid(guid, class_id), 3);
    static const Entry initial = {.size = sizeof(Entry)};
    Entry entry = {.size = sizeof entry};
    probe(set, &entry);
    CHECK(match(&initial, &entry, sizeof entry), 4);
    entry.size = 0;
    probe(set, &entry);
    CHECK(SetupDiDestroyDeviceInfoList(set), 2);
    finish(0);
}
