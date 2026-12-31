// Execute only against this runtime's own in-memory PnP bus.
#include "api.h"
API H CreateFileW(const W *, U, U, H, U, U, H);
API H CreateFileA(const char *, U, U, H, U, U, H);
API int DeviceIoControl(H, U, const void *, U, H, U, U *, H);
API int CloseHandle(H);
API U CM_Get_Device_Interface_ListW(const B *, const W *, W *, U, U);
API U CM_Locate_DevNodeW(U *, const W *, U);
API U CM_Locate_DevNodeA(U *, const char *, U);
API U CM_Get_Device_ID_Size(U *, U, U);
API U CM_Get_Device_IDW(U, W *, U, U);
API U CM_Get_Device_IDA(U, char *, U, U);
API U CM_Get_DevNode_Status(U *, U *, U, U);
API U CM_Get_Parent(U *, U, U);
API U CM_Get_Child(U *, U, U);
API U CM_Get_Sibling(U *, U, U);
typedef struct {
    U size;
    W path[128];
} DetailW;
typedef struct {
    U size;
    char path[128];
} DetailA;
static DetailW wide;
static DetailA narrow;
static W device_id[64], peer_id[64], paths[128];
static char alias[64], copy[64];
static void node(H set, Entry *item) {
    U n, count, id = item->value, temp, root;
    CHECK(id && !CM_Get_Device_ID_Size(&n, id, 0) && n && n < 63, 21);
    CHECK(!SetupDiGetDeviceInstanceIdW(set, item, 0, 0, &count) && GetLastError() == 122 &&
              count == n + 1,
          22);
    CHECK(SetupDiGetDeviceInstanceIdW(set, item, device_id, count, 0), 23);
    CHECK(SetupDiGetDeviceInstanceIdA(set, item, alias, count, 0), 24);
    CHECK(!CM_Locate_DevNodeA(&temp, alias, 0) && temp == id, 25);
    CHECK(!CM_Locate_DevNodeW(&temp, device_id, 0) && temp == id, 26);
    CHECK(!CM_Get_Device_IDA(id, copy, count, 0), 27);
    peer_id[n] = 0x1234;
    CHECK(CM_Get_Device_IDW(id, peer_id, n, 0) == 26 && peer_id[n] == 0x1234, 28);
    for (U i = 0; i < n; ++i)
        CHECK(device_id[i] && device_id[i] == peer_id[i] && device_id[i] == (B)copy[i] &&
                  alias[i] == copy[i],
              29);
    CHECK(!device_id[n] && !copy[n] && !alias[n], 30);
    CHECK(!CM_Get_Device_IDW(id, peer_id, n + 1, 0) && !peer_id[n], 31);
    CHECK(!CM_Get_Parent(&root, id, 0) && root && root != id, 32);
    CHECK(!CM_Get_Child(&temp, root, 0) && temp == id, 33);
    CHECK(!CM_Locate_DevNodeW(&temp, 0, 0) && temp == root, 34);
    CHECK(CM_Get_Sibling(&temp, id, 0) == 13 && CM_Get_Child(&temp, id, 0) == 13, 35);
    CHECK(CM_Get_Parent(&temp, root, 0) == 13 && CM_Get_Child(&temp, root, 1) == 4, 36);
    CHECK(!CM_Get_DevNode_Status(&count, &temp, id, 0) && (count & 10) == 10 && !(count & 0x400) &&
              !temp,
          37);
    CHECK(CM_Locate_DevNodeW(&temp, L"ROOT\\MISSING\\0000", 0) == 13, 38);
}
static void inspect(H handle, U opens) {
    U stats[2], n;
    CHECK(handle && handle != (H)-1, 40);
    CHECK(DeviceIoControl(handle, Inspect, 0, 0, stats, 8, &n, 0) && n == 8 && stats[0] == opens &&
              !stats[1],
          41);
    CHECK(CloseHandle(handle), 42);
}
static void detail(H set, Entry *interface) {
    Entry owner = {.size = 32};
    U bytes;
    CHECK(!SetupDiGetDeviceInterfaceDetailW(set, interface, 0, 0, &bytes, &owner) &&
              GetLastError() == 122 && bytes > 8 && bytes < sizeof wide && !(bytes & 1),
          50);
    CHECK(owner.value && !same_guid(class_id, owner.id), 51);
    node(set, &owner);
    wide.size = 8;
    wide.path[0] = 0x1234;
    CHECK(!SetupDiGetDeviceInterfaceDetailW(set, interface, &wide, bytes - 1, 0, 0) &&
              GetLastError() == 122 && wide.path[0] == 0x1234,
          52);
    U n = (bytes - 4) / 2;
    wide.path[n] = 0x7777;
    CHECK(SetupDiGetDeviceInterfaceDetailW(set, interface, &wide, bytes, 0, 0) &&
              wide.path[n] == 0x7777 && !wide.path[n - 1],
          53);
    narrow.size = 8;
    narrow.path[n] = 7;
    CHECK(SetupDiGetDeviceInterfaceDetailA(set, interface, &narrow, n + 4, &bytes, 0) &&
              narrow.path[n] == 7 && bytes == n + 4,
          54);
    CHECK(!CM_Get_Device_Interface_ListW(class_id, device_id, paths, 128, 0), 55);
    for (U i = 0; i < n; ++i)
        CHECK(wide.path[i] == paths[i] && wide.path[i] == (B)narrow.path[i], 56);
    CHECK(wide.path[0] && !paths[n], 57);
    inspect(CreateFileW(wide.path, 0x80000000, 0, 0, 3, 0, 0), 1);
    inspect(CreateFileA(narrow.path, 0x80000000, 0, 0, 3, 0, 0), 2);
    wide.size = 6;
    CHECK(!SetupDiGetDeviceInterfaceDetailW(set, interface, &wide, sizeof wide, 0, 0) &&
              GetLastError() == 1784,
          58);
}
static void lifetime(H old, Entry *interface) {
    H sets[16];
    for (U i = 0; i < 16; ++i) {
        sets[i] = SetupDiCreateDeviceInfoList(0, 0);
        CHECK(sets[i] != (H)-1 && sets[i] != old, 61);
    }
    CHECK(SetupDiCreateDeviceInfoList(0, 0) == (H)-1 && GetLastError() == 8, 62);
    for (U i = 0; i < 16; ++i)
        CHECK(SetupDiDestroyDeviceInfoList(sets[i]), 63);
    H next = SetupDiGetClassDevsW(class_id, device_id, 0, 18);
    CHECK(next != (H)-1 && next != old, 64);
    CHECK(!SetupDiGetDeviceInterfaceDetailW(next, interface, 0, 0, 0, 0) && GetLastError() == 87,
          65);
    CHECK(!SetupDiEnumDeviceInterfaces(old, 0, class_id, 0, interface) && GetLastError() == 6, 66);
    CHECK(!SetupDiDestroyDeviceInfoList(old) && GetLastError() == 6, 67);
    CHECK(SetupDiEnumDeviceInterfaces(next, 0, class_id, 0, interface), 68);
    CHECK(SetupDiDestroyDeviceInfoList(next), 69);
}
void start(void) {
    H s = SetupDiGetClassDevsW(class_id, 0, 0, 18);
    CHECK(s && s != (H)-1, 1);
    Entry e = {.size = 32}, face = {.size = 32}, d = {.size = 32};
    CHECK(SetupDiEnumDeviceInfo(s, 0, &e), 2);
    CHECK(!SetupDiEnumDeviceInfo(s, 1, &d) && GetLastError() == 259, 3);
    CHECK(SetupDiEnumDeviceInterfaces(s, &e, class_id, 0, &face) && same_guid(face.id, class_id) &&
              (face.value & 1),
          4);
    CHECK(!SetupDiEnumDeviceInterfaces(s, 0, class_id, 1, &d) && GetLastError() == 259, 5);
    detail(s, &face);
    H other = SetupDiGetClassDevsA(e.id, "ROOT", 0, 2);
    B check[16];
    CHECK(other != (H)-1 && SetupDiGetDeviceInfoListClass(other, check) && same_guid(e.id, check),
          6);
    CHECK(SetupDiEnumDeviceInfo(other, 0, &d) && d.value == e.value, 7);
    CHECK(!SetupDiEnumDeviceInterfaces(other, &d, class_id, 0, &face) && GetLastError() == 259, 8);
    CHECK(!SetupDiEnumDeviceInterfaces(s, &d, class_id, 0, &face) && GetLastError() == 87, 9);
    d.size = 28;
    CHECK(!SetupDiEnumDeviceInfo(s, 0, &d) && GetLastError() == 1784, 10);
    CHECK(SetupDiDestroyDeviceInfoList(other), 11);
    CHECK(SetupDiDestroyDeviceInfoList(s), 12);
    lifetime(s, &face);
    ExitProcess(0);
}
