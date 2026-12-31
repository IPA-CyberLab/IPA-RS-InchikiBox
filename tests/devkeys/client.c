// Compare SetupAPI and Configuration Manager with an independent table.
// Consumers do not depend on enumeration order.
#include "../setupdev/api.h"
#include "values.h"
API void SetLastError(U);
API int SetupDiGetDevicePropertyKeys(H, Entry *, Property *, U, U *, U);
API int SetupDiGetDevicePropertyW(H, Entry *, const Property *, U *, B *, U, U *, U);
API U CM_Get_DevNode_Property_Keys(U, Property *, U *, U);
API U CM_Get_DevNode_PropertyW(U, const Property *, U *, B *, U *, U);
API U CM_Get_Parent(U *, U, U);
static void value(H set, Entry *e, const Property *key, const Record *r) {
    B out[132];
    U n = r->size, type = ~0u, size = 0;
    CHECK(n && n < sizeof out, 20);
    CHECK(!SetupDiGetDevicePropertyW(set, e, key, &type, 0, 0, &size, 0) && GetLastError() == 122 &&
              size == n,
          21);
    out[0] = out[n - 1] = out[n] = 0x59;
    CHECK(!SetupDiGetDevicePropertyW(set, e, key, &type, out, n - 1, &size, 0) &&
              GetLastError() == 122 && size == n && out[0] == 0x59 && out[n - 1] == 0x59,
          22);
    type = 0;
    CHECK(SetupDiGetDevicePropertyW(set, e, key, &type, out, n, &size, 0) && size == n &&
              type == r->type && match(out, r->data, n) && out[n] == 0x59,
          23);
    CHECK(SetupDiGetDevicePropertyW(set, e, key, &type, out, n, 0, 0), 24);
    SetLastError(0x413);
    type = size = 0;
    CHECK(CM_Get_DevNode_PropertyW(e->value, key, &type, 0, &size, 0) == 26 && size == n, 25);
    size = n - 1;
    out[0] = out[n - 1] = 0x87;
    CHECK(CM_Get_DevNode_PropertyW(e->value, key, &type, out, &size, 0) == 26 && size == n &&
              out[0] == 0x87 && out[n - 1] == 0x87,
          26);
    type = 0;
    CHECK(!CM_Get_DevNode_PropertyW(e->value, key, &type, out, &size, 0) && size == n &&
              type == r->type && match(out, r->data, n) && out[n] == 0x59,
          27);
    CHECK(GetLastError() == 0x413, 28);
}
static void walk(H set, Entry *e, Property *list, int inspect) {
    U seen = 0;
    for (U i = 0; i < Keys; ++i) {
        U j = 0;
        while (j < Keys && !match(list + i, &bus[j].key, sizeof(Property)))
            ++j;
        CHECK(j < Keys && !(seen & (1u << j)), 14);
        seen |= 1u << j;
        if (inspect)
            value(set, e, list + i, bus + j);
    }
    CHECK(seen == (1u << Keys) - 1, 15);
}
void start(void) {
    H set = SetupDiGetClassDevsW(class_id, 0, 0, 18);
    Entry e = {.size = sizeof e};
    CHECK(set != (H)-1 && SetupDiEnumDeviceInfo(set, 0, &e) && same_guid(e.id, class_bytes), 1);
    U n = 0, type;
    Property list[Keys + 1];
    list[0].id = list[Keys - 1].id = list[Keys].id = 77;
    CHECK(!SetupDiGetDevicePropertyKeys(set, &e, 0, 0, &n, 0) && GetLastError() == 122 && n == Keys,
          2);
    CHECK(!SetupDiGetDevicePropertyKeys(set, &e, list, Keys - 1, &n, 0) && GetLastError() == 122 &&
              n == Keys && list[0].id == 77 && list[Keys - 1].id == 77,
          3);
    CHECK(SetupDiGetDevicePropertyKeys(set, &e, list, Keys, &n, 0) && n == Keys &&
              list[Keys].id == 77,
          4);
    walk(set, &e, list, 1);
    list[0].id = list[Keys - 1].id = 55;
    n = 0;
    SetLastError(0x517);
    CHECK(CM_Get_DevNode_Property_Keys(e.value, 0, &n, 0) == 26 && n == Keys, 5);
    --n;
    CHECK(CM_Get_DevNode_Property_Keys(e.value, list, &n, 0) == 26 && n == Keys &&
              list[0].id == 55 && list[Keys - 1].id == 55,
          6);
    CHECK(!CM_Get_DevNode_Property_Keys(e.value, list, &n, 0) && n == Keys && list[Keys].id == 77 &&
              GetLastError() == 0x517,
          7);
    walk(set, &e, list, 0);
    U root;
    CHECK(!CM_Get_Parent(&root, e.value, 0) && root != e.value, 8);
    static const Property id = INSTANCE;
    CHECK(!CM_Get_DevNode_Property_Keys(root, list, &n, 0) && n == 1 && match(list, &id, sizeof id),
          9);
    B buffer[96];
    n = sizeof buffer;
    CHECK(!CM_Get_DevNode_PropertyW(root, &id, &type, buffer, &n, 0) && type == 18 &&
              n == sizeof parent_name && match(buffer, parent_name, n),
          10);
    CHECK(CM_Get_DevNode_PropertyW(root, &bus[0].key, &type, buffer, &n, 0) == 37, 11);
    CHECK(CM_Get_DevNode_Property_Keys(~0u, list, &n, 0) == 13, 12);
    CHECK(CM_Get_DevNode_Property_Keys(e.value, list, 0, 0) == 3, 13);
    CHECK(!SetupDiGetDevicePropertyW(set, &e, &absent, &type, buffer, n, 0, 0) &&
              GetLastError() == 1168,
          30);
    CHECK(!SetupDiGetDevicePropertyW(set, &e, &invalid, &type, buffer, n, 0, 0) &&
              GetLastError() == 0xe0000209,
          31);
    CHECK(!SetupDiGetDevicePropertyW(set, &e, &id, &type, 0, 1, 0, 0) && GetLastError() == 1784,
          32);
    CHECK(!SetupDiGetDevicePropertyW(set, &e, &id, &type, 0, 0, &n, 1) && GetLastError() == 1004,
          33);
    CHECK(!SetupDiGetDevicePropertyKeys(set, &e, 0, 0, &n, 1) && GetLastError() == 1004, 34);
    CHECK(CM_Get_DevNode_PropertyW(e.value, &absent, &type, buffer, &n, 0) == 37, 35);
    CHECK(CM_Get_DevNode_PropertyW(e.value, &invalid, &type, buffer, &n, 0) == 53, 36);
    CHECK(CM_Get_DevNode_PropertyW(e.value, &id, 0, buffer, &n, 0) == 3, 37);
    CHECK(CM_Get_DevNode_PropertyW(e.value, &id, &type, buffer, &n, 1) == 4, 38);
    e.reserved++;
    CHECK(!SetupDiGetDevicePropertyKeys(set, &e, list, Keys, 0, 0) && GetLastError() == 87, 39);
    e.reserved--;
    CHECK(SetupDiDestroyDeviceInfoList(set), 40);
    CHECK(!SetupDiGetDevicePropertyW(set, &e, &id, &type, 0, 0, &n, 0) && GetLastError() == 6, 41);
    ExitProcess(0);
}
