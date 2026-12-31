// Read-only queries on the interpreter's own single-device bus.
#include "../setupdev/api.h"
#include "values.h"
API void SetLastError(U);
API int SetupDiGetDeviceRegistryPropertyW(H, Entry *, U, U *, B *, U, U *);
API int SetupDiGetDeviceRegistryPropertyA(H, Entry *, U, U *, B *, U, U *);
API U CM_Get_DevNode_Registry_PropertyW(U, U, U *, void *, U *, U);
API U CM_Get_DevNode_Registry_PropertyA(U, U, U *, void *, U *, U);
static void inspect(H set, Entry *item, U sp, U type, const B *data, U n, int wide) {
    int (*get)(H, Entry *, U, U *, B *, U, U *) =
        wide ? SetupDiGetDeviceRegistryPropertyW : SetupDiGetDeviceRegistryPropertyA;
    U (*read)
    (U, U, U *, void *, U *, U) =
        wide ? CM_Get_DevNode_Registry_PropertyW : CM_Get_DevNode_Registry_PropertyA;
    B out[132];
    U size = 0, tag = ~0u;
    CHECK(n && n + 1 < sizeof out, 9);
    CHECK(!get(set, item, sp, 0, 0, 0, &size) && GetLastError() == 122 && size == n, 10);
    out[0] = out[n - 1] = out[n] = 0x55;
    CHECK(!get(set, item, sp, &tag, out, n - 1, &size) && GetLastError() == 122 && size == n &&
              out[0] == 0x55 && out[n - 1] == 0x55,
          11);
    size = tag = ~0u;
    CHECK(get(set, item, sp, &tag, out, n, &size) && size == n && tag == type &&
              equal(out, data, n) && out[n] == 0x55,
          12);
    CHECK(get(set, item, sp, 0, out, sizeof out, 0) && equal(out, data, n) && out[n] == 0x55, 13);
    SetLastError(0x514);
    U node = item->value, cm = sp + 1;
    tag = ~0u;
    size = 0;
    CHECK(read(node, cm, 0, 0, &size, 0) == 26 && size == n, 14);
    out[0] = out[n - 1] = 0x55;
    size = n - 1;
    CHECK(read(node, cm, 0, out, &size, 0) == 26 && size == n && out[0] == 0x55 &&
              out[n - 1] == 0x55,
          15);
    CHECK(!read(node, cm, &tag, out, &size, 0) && size == n && tag == type && equal(out, data, n) &&
              out[n] == 0x55,
          16);
    CHECK(GetLastError() == 0x514, 17);
}
void start(void) {
    H set = SetupDiGetClassDevsW(class_id, 0, 0, 18);
    Entry item = {.size = sizeof item};
    CHECK(set != (H)-1 && SetupDiEnumDeviceInfo(set, 0, &item) && !same_guid(item.id, class_id), 1);
    for (U i = 0; i < sizeof values / sizeof *values; ++i) {
        const Expected *e = &values[i];
        inspect(set, &item, e->sp, e->type, e->w, e->nw, 1);
        inspect(set, &item, e->sp, e->type, e->a, e->na, 0);
    }
    static const U properties[] = {0x22, 1, 0x100};
    for (U i = 0; i < 3; ++i)
        for (U wide = 0; wide <= 1; ++wide)
            inspect(set, &item, 25 + i, 4, (const B *)&properties[i], 4, wide);
    B out = 0x67;
    U n = 1;
    CHECK(!SetupDiGetDeviceRegistryPropertyW(set, &item, 4, 0, &out, 1, &n) &&
              GetLastError() == 13 && out == 0x67,
          20);
    CHECK(CM_Get_DevNode_Registry_PropertyA(item.value, 5, 0, &out, &n, 0) == 37, 21);
    CHECK(CM_Get_DevNode_Registry_PropertyW(item.value, 0, 0, &out, &n, 0) == 53, 22);
    CHECK(CM_Get_DevNode_Registry_PropertyW(item.value, 1, 0, &out, 0, 0) == 3, 23);
    CHECK(CM_Get_DevNode_Registry_PropertyW(item.value, 1, 0, &out, &n, 1) == 4, 24);
    CHECK(CM_Get_DevNode_Registry_PropertyW(~0u, 1, 0, &out, &n, 0) == 13, 25);
    CHECK(!SetupDiGetDeviceRegistryPropertyW(set, &item, 1, 0, 0, 1, &n) && GetLastError() == 87 &&
              out == 0x67,
          26);
    item.reserved++;
    CHECK(!SetupDiGetDeviceRegistryPropertyA(set, &item, 1, 0, 0, 0, &n) && GetLastError() == 87,
          27);
    item.reserved--;
    CHECK(SetupDiDestroyDeviceInfoList(set), 28);
    CHECK(!SetupDiGetDeviceRegistryPropertyW(set, &item, 0, 0, 0, 0, &n) && GetLastError() == 6,
          29);
    ExitProcess(0);
}
