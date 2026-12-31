// Only the private in-memory bus receives these opens. An information
// set can forget an element without changing the device or another set.
#include "edit.h"
API H CreateFileW(const W *, U, U, H, U, U, H);
API int CloseHandle(H);
API int DeviceIoControl(H, U, const void *, U, H, U, U *, H);
API int SetupDiGetDevicePropertyKeys(H, Entry *, void *, U, U *, U);
API int SetupDiGetDeviceRegistryPropertyA(H, Entry *, U, U *, B *, U, U *);
static void select_member(H s, Entry *member, U code) {
    Entry read = {.size = 32};
    CHECK(SetupDiSetSelectedDevice(s, member), code);
    CHECK(SetupDiGetSelectedDevice(s, &read) && read.reserved == member->reserved &&
              read.value == member->value && same_guid(read.id, member->id),
          code + 1);
}
static void root_member(H s, Entry *root) {
    static const char name[] = "HTREE\\ROOT\\0";
    char text[32];
    U n;
    CHECK(SetupDiOpenDeviceInfoW(s, 0, 0, 0, root), 10);
    CHECK(SetupDiOpenDeviceInfoA(s, "", 0, 0, 0), 11);
    CHECK(SetupDiGetDeviceInstanceIdA(s, root, text, sizeof text, &n) && n == sizeof name, 12);
    for (U i = 0; i < n; i++)
        CHECK(text[i] == name[i], 13);
    CHECK(!SetupDiGetDevicePropertyKeys(s, root, 0, 0, &n, 0) && GetLastError() == 122 && n == 1,
          14);
    CHECK(!SetupDiGetDeviceRegistryPropertyA(s, root, 0, 0, 0, 0, &n) && GetLastError() == 13, 15);
    select_member(s, root, 16);
}
static void separate(H s, Entry *e, Entry *face) {
    H other = SetupDiCreateDeviceInfoListExA(e->id, 0, 0, 0);
    Entry copy = {.size = 32}, detail = {.size = 32};
    CHECK(other != (H)-1 && SetupDiOpenDeviceInterfaceA(other, TEST_PATH_A, 0, &detail), 30);
    CHECK(SetupDiEnumDeviceInfo(other, 0, &copy) && copy.value == e->value &&
              same_guid(copy.id, e->id) && copy.reserved != e->reserved,
          31);
    CHECK(!SetupDiSetSelectedDevice(s, &copy) && GetLastError() == 87, 32);
    CHECK(!SetupDiDeleteDeviceInterfaceData(other, face) && GetLastError() == 87, 33);
    CHECK(!SetupDiDeleteDeviceInfo(other, e) && GetLastError() == 87, 34);
    CHECK(SetupDiDeleteDeviceInfo(other, &copy), 35);
    CHECK(!SetupDiEnumDeviceInterfaces(other, 0, class_id, 0, &detail) && GetLastError() == 259,
          36);
    CHECK(SetupDiDestroyDeviceInfoList(other), 37);
    other = SetupDiCreateDeviceInfoListExW(class_id, 0, 0, 0);
    CHECK(other != (H)-1 && !SetupDiOpenDeviceInfoA(other, TEST_INSTANCE_A, 0, 0, &copy) &&
              GetLastError() == 0xe0000201u,
          38);
    CHECK(!SetupDiOpenDeviceInterfaceW(other, TEST_PATH_W, 0, 0) && GetLastError() == 0xe0000201u,
          39);
    CHECK(!SetupDiEnumDeviceInfo(other, 0, &copy) && GetLastError() == 259, 40);
    CHECK(SetupDiDestroyDeviceInfoList(other), 41);
}
void start(void) {
    H s = SetupDiCreateDeviceInfoList(0, 0);
    Entry root = {.size = 32}, e = {.size = 32}, f = {.size = 32}, out = {.size = 32},
          bad = {.size = 28};
    CHECK(s != (H)-1 && !SetupDiGetSelectedDevice(s, &e) && GetLastError() == 0xe0000211u, 1);
    CHECK(!SetupDiOpenDeviceInterfaceW(s, TEST_PATH_W, 1, &f) && GetLastError() == 0xe0000225u, 2);
    CHECK(!SetupDiEnumDeviceInfo(s, 0, &out) && GetLastError() == 259, 3);
    CHECK(!SetupDiOpenDeviceInfoW(s, TEST_INSTANCE_W, 0, 0, &bad) && GetLastError() == 1784, 4);
    CHECK(SetupDiEnumDeviceInfo(s, 0, &e) && !same_guid(class_id, e.id), 5);
    CHECK(SetupDiOpenDeviceInfoA(s, TEST_INSTANCE_A, 0, 0, &out) && e.reserved == out.reserved, 6);
    CHECK(!SetupDiOpenDeviceInterfaceA(s, TEST_PATH_A, 1, &bad) && GetLastError() == 1784, 7);
    CHECK(SetupDiEnumDeviceInterfaces(s, &e, class_id, 0, &f), 8);
    CHECK(SetupDiOpenDeviceInterfaceW(s, TEST_PATH_W, 1, &out) && f.reserved == out.reserved, 9);
    root_member(s, &root);
    CHECK(root.value != e.value && SetupDiEnumDeviceInfo(s, 1, &out) && out.value == root.value,
          18);
    CHECK(!SetupDiEnumDeviceInfo(s, 2, &out) && GetLastError() == 259, 19);
    CHECK(!SetupDiEnumDeviceInterfaces(s, &root, class_id, 0, &out) && GetLastError() == 259, 20);
    select_member(s, &e, 21);
    separate(s, &e, &f);
    CHECK(SetupDiDeleteDeviceInterfaceData(s, &f), 42);
    CHECK(!SetupDiEnumDeviceInterfaces(s, &e, class_id, 0, &out) && GetLastError() == 259, 43);
    CHECK(SetupDiGetSelectedDevice(s, &out) && out.value == e.value, 44);
    CHECK(SetupDiOpenDeviceInterfaceW(s, TEST_PATH_W, 1, &out) && out.reserved != f.reserved, 45);
    CHECK(!SetupDiDeleteDeviceInterfaceData(s, &f) && GetLastError() == 87, 46);
    H disk = CreateFileW(TEST_PATH_W, 0x80000000u, 0, 0, 3, 0, 0);
    CHECK(disk && disk != (H)-1, 47);
    CHECK(SetupDiDeleteDeviceInfo(s, &e), 48);
    CHECK(!SetupDiGetSelectedDevice(s, &out) && GetLastError() == 0xe0000211u, 49);
    CHECK(!SetupDiEnumDeviceInterfaces(s, 0, class_id, 0, &out) && GetLastError() == 259, 50);
    CHECK(SetupDiEnumDeviceInfo(s, 0, &out) && out.value == root.value, 51);
    CHECK(SetupDiOpenDeviceInterfaceA(s, TEST_PATH_A, 0, 0), 52);
    CHECK(SetupDiEnumDeviceInfo(s, 1, &out) && out.value == e.value && out.reserved != e.reserved,
          53);
    CHECK(!SetupDiDeleteDeviceInfo(s, &e) && GetLastError() == 87, 54);
    CHECK(SetupDiDeleteDeviceInfo(s, &root), 55);
    CHECK(SetupDiEnumDeviceInterfaces(s, &out, class_id, 0, &f), 56);
    CHECK(SetupDiDestroyDeviceInfoList(s), 57);
    U info[2], n;
    CHECK(DeviceIoControl(disk, Inspect, 0, 0, info, 8, &n, 0) && n == 8 && info[0] == 1, 58);
    CHECK(CloseHandle(disk), 59);
    ExitProcess(0);
}
