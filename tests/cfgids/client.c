// Find the private bus by enumeration, then use only the returned IDs
// and paths to select a device, issue an IOCTL and look it up by class.
#include "../setupedit/edit.h"
API U CM_Enumerate_Classes(U, B *, U);
API U CM_Enumerate_EnumeratorsW(U, W *, U *, U);
API U CM_Enumerate_EnumeratorsA(U, char *, U *, U);
API U CM_Get_Device_ID_List_SizeA(U *, const char *, U);
API U CM_Get_Device_ID_List_SizeW(U *, const W *, U);
API U CM_Get_Device_ID_ListA(const char *, char *, U, U);
API U CM_Get_Device_ID_ListW(const W *, W *, U, U);
API U CM_Get_Device_Interface_List_SizeA(U *, const B *, const char *, U);
API U CM_Get_Device_Interface_ListA(const B *, const char *, char *, U, U);
API U CM_Locate_DevNodeA(U *, const char *, U);
API U CM_Get_Parent(U *, U, U);
API int SetupDiGetDeviceRegistryPropertyW(H, Entry *, U, U *, B *, U, U *);
API H CreateFileA(const char *, U, U, H, U, U, H);
API int DeviceIoControl(H, U, const void *, U, H, U, U *, H);
API int CloseHandle(H);
static W wide[128], owner[64], cls[64];
static char list[128], device[64], root[64], paths[128];
static B setup[16], face[16];
static void enums(void) {
    U n = 2;
    W w[16] = {1};
    char a[16] = {1};
    CHECK(CM_Enumerate_EnumeratorsW(0, w, &n, 0) == 26 && n > 2 && n < 16 && w[0] == 1, 1);
    for (U i = 0; i < 2; ++i) {
        U size = 16;
        n = 16;
        CHECK(!CM_Enumerate_EnumeratorsW(i, w, &n, 0) && n <= 16 && n >= 2 && !w[n - 1], 2);
        CHECK(!CM_Enumerate_EnumeratorsA(i, a, &size, 0) && size == n, 3);
        for (U j = 0; j < n; ++j)
            CHECK(w[j] == (B)a[j], 4);
        U m;
        char *dest = i ? device : root;
        CHECK(!CM_Get_Device_ID_List_SizeA(&m, a, 257) && m > 2 && m < 63, 5);
        dest[m] = 7;
        CHECK(!CM_Get_Device_ID_ListA(a, dest, m, 257) && dest[m] == 7 && !dest[m - 1] &&
                  !dest[m - 2] && dest[m - 3],
              6);
    }
    CHECK(CM_Enumerate_EnumeratorsA(2, a, &n, 0) == 37, 7);
    CHECK(CM_Enumerate_EnumeratorsW(0, w, &n, 1) == 4, 8);
    CHECK(!CM_Enumerate_Classes(0, setup, 0) && !CM_Enumerate_Classes(0, face, 1), 9);
    CHECK(!same_guid(setup, face) && same_guid(face, class_id), 10);
    CHECK(CM_Enumerate_Classes(1, face, 1) == 37 && CM_Enumerate_Classes(0, setup, 2) == 4, 11);
}
static void verify_list(const char *filter, U flag, const char *one, const char *two) {
    W input[64];
    if (filter)
        for (U i = 0;; i++) {
            CHECK(i < 64, 12);
            input[i] = filter[i];
            if (!filter[i])
                break;
        }
    U n, m;
    CHECK(!CM_Get_Device_ID_List_SizeW(&n, filter ? input : 0, flag) && n > 0 && n < 127, 13);
    CHECK(!CM_Get_Device_ID_List_SizeA(&m, filter, flag) && m == n, 14);
    wide[0] = wide[n] = 17;
    list[0] = list[n] = 17;
    if (n > 1) {
        CHECK(CM_Get_Device_ID_ListW(filter ? input : 0, wide, n - 1, flag) == 26 && wide[0] == 17,
              15);
        CHECK(CM_Get_Device_ID_ListA(filter, list, n - 1, flag) == 26 && list[0] == 17, 16);
    }
    CHECK(!CM_Get_Device_ID_ListW(filter ? input : 0, wide, n, flag) && wide[n] == 17, 17);
    CHECK(!CM_Get_Device_ID_ListA(filter, list, n, flag) && list[n] == 17, 18);
    U pos = 0;
    for (U i = 0; i < 2; i++) {
        const char *part = i ? two : one;
        if (part)
            do {
                CHECK(pos < n && list[pos] == *part && wide[pos] == (B)*part, 19);
                ++pos;
            } while (*part++);
    }
    CHECK(pos + 1 == n && !list[pos] && !wide[pos], 20);
}
static void open_found(void) {
    U node, parent, found, n, type, stats[2];
    H s = SetupDiCreateDeviceInfoList(setup, 0);
    Entry e = {.size = 32}, f = {.size = 32};
    CHECK(s != (H)-1 && SetupDiOpenDeviceInfoA(s, device, 0, 0, &e), 21);
    CHECK(!CM_Locate_DevNodeA(&node, device, 0) && node == e.value, 22);
    CHECK(!CM_Get_Parent(&parent, node, 0) && !CM_Locate_DevNodeA(&found, root, 0) &&
              found == parent,
          23);
    CHECK(SetupDiGetDeviceRegistryPropertyW(s, &e, 8, &type, (B *)cls, sizeof cls, &n) && type == 1,
          24);
    CHECK(!CM_Get_Device_ID_List_SizeW(&n, cls, 768) && n > 2 && n < 64, 25);
    CHECK(!CM_Get_Device_ID_ListW(cls, owner, n, 768), 26);
    for (U i = 0; i < n; i++)
        CHECK(owner[i] == (B)device[i], 27);
    CHECK(!CM_Get_Device_Interface_List_SizeA(&n, face, device, 0) && n > 2 && n < sizeof paths,
          28);
    CHECK(!CM_Get_Device_Interface_ListA(face, device, paths, n, 0), 29);
    CHECK(SetupDiOpenDeviceInterfaceA(s, paths, 1, &f) && same_guid(face, f.id), 30);
    H h = CreateFileA(paths, 0x80000000u, 0, 0, 3, 0, 0);
    CHECK(h && h != (H)-1 && DeviceIoControl(h, Inspect, 0, 0, stats, 8, &n, 0) && n == 8 &&
              stats[0] == 1,
          31);
    CHECK(CloseHandle(h) && SetupDiDestroyDeviceInfoList(s), 32);
}
void start(void) {
    enums();
    verify_list(0, 0, root, device);
    verify_list("ignored", 256, root, device);
    verify_list(root, 288, device, 0);
    verify_list(device, 32, 0, 0);
    verify_list("root\\inchiki", 1, device, 0);
    verify_list("htree\\Root", 1, root, 0);
    verify_list("root\\absent", 257, 0, 0);
    verify_list("{407a6f75-92e0-4c75-b1cd-be56294126d7}", 512, device, 0);
    verify_list("{6c2e6cf4-a9d4-4a2c-80c1-fd74284f64f7}", 768, 0, 0);
    open_found();
    U n = 91;
    CHECK(CM_Get_Device_ID_List_SizeA(&n, root, 33) == 4 && n == 91, 33);
    CHECK(CM_Get_Device_ID_List_SizeA(&n, 0, 512) == 3 && n == 91, 34);
    CHECK(CM_Get_Device_ID_List_SizeA(&n, "invalid", 512) == 31 && n == 91, 35);
    CHECK(CM_Get_Device_ID_List_SizeA(&n, "Absent", 32) == 13 && n == 91, 36);
    CHECK(CM_Get_Device_ID_List_SizeA(&n, "Inchiki", 2) == 52 && n == 91, 37);
    CHECK(CM_Get_Device_ID_List_SizeA(&n, "Inchiki", 0x10000042u) == 52 && n == 91, 38);
    ExitProcess(0);
}
