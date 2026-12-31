// Input: two bytes, old and new. Zero denotes absence and 255 requests a
// read-only visit. The broker has no knowledge of this test convention.
#include "../ifacekeys/properties.h"
#include "../ifacelive/custom.h"
API H GetStdHandle(U);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int CloseHandle(H);
API int SetupDiGetDevicePropertyKeys(H, Entry *, InterfaceKey *, U, U *, U);
API int SetupDiGetDevicePropertyW(H, Entry *, const InterfaceKey *, U *, B *, U, U *, U);
API U CM_Get_DevNode_Property_Keys(U, InterfaceKey *, U *, U);
API U CM_Get_DevNode_PropertyW(U, const InterfaceKey *, U *, B *, U *, U);
API U CM_Get_Parent(U *, U, U);
static H set;
static Entry face = {.size = 32}, node = {.size = 32};
static struct {
    U size;
    W path[128];
} detail = {.size = 8};
static int equal(const void *a, const void *b, U n) {
    for (U i = 0; i < n; ++i)
        if (((const B *)a)[i] != ((const B *)b)[i])
            return 0;
    return 1;
}
static void keys(const InterfaceKey *list, U n, U value) {
    U title = 0, number = 0;
    for (U i = 0; i < n; i++) {
        if (equal(list + i, &title_key, 20))
            title++;
        if (equal(list + i, &number_key, 20))
            number++;
    }
    CHECK(number == !!value && title == !!value, 10);
}
static void property(const InterfaceKey *key, const void *expected, U size, U kind) {
    B data[40];
    U bytes = 0, type = 0;
    CHECK(!SetupDiGetDevicePropertyW(set, &node, key, &type, 0, 0, &bytes, 0), 11);
    if (!size) {
        CHECK(GetLastError() == 1168, 12);
        CHECK(CM_Get_DevNode_PropertyW(node.value, key, &type, 0, &bytes, 0) == 37, 13);
        return;
    }
    CHECK(GetLastError() == 122 && bytes == size && bytes < sizeof data, 14);
    data[0] = data[size] = 0xa7;
    bytes--;
    CHECK(CM_Get_DevNode_PropertyW(node.value, key, &type, data, &bytes, 0) == 26 &&
              bytes == size && data[0] == 0xa7,
          15);
    CHECK(CM_Get_DevNode_PropertyW(node.value, key, &type, data, &bytes, 0) == 0 && type == kind &&
              bytes == size && equal(data, expected, size),
          16);
    type = 0;
    data[0] = 0;
    CHECK(SetupDiGetDevicePropertyW(set, &node, key, &type, data, size, &bytes, 0) &&
              type == kind && bytes == size && equal(data, expected, size) && data[size] == 0xa7,
          17);
}
static void verify(U value) {
    InterfaceKey list[17];
    U n = 0, wanted = value ? 17 : 15, type = 0, number = 0, parent;
    CHECK(!SetupDiGetDevicePropertyKeys(set, &node, 0, 0, &n, 0) && GetLastError() == 122 &&
              n == wanted,
          20);
    CHECK(SetupDiGetDevicePropertyKeys(set, &node, list, wanted, &n, 0) && n == wanted, 21);
    keys(list, n, value);
    n = 17;
    CHECK(!CM_Get_DevNode_Property_Keys(node.value, list, &n, 0) && n == wanted, 22);
    keys(list, n, value);
    property(&number_key, &value, value ? 4 : 0, 7);
    property(&title_key, title_text, value ? sizeof title_text : 0, 18);
    CHECK(!CM_Get_Parent(&parent, node.value, 0), 23);
    n = 4;
    CHECK(CM_Get_DevNode_PropertyW(parent, &number_key, &type, (B *)&number, &n, 0) == 37, 24);
    CHECK(SetupDiGetDeviceInterfacePropertyW(set, &face, &number_key, &type, (B *)&number, 4, &n,
                                             0) &&
              n == 4 && number == 17 && type == 7,
          25);
}
void start(void) {
    B input[2];
    U n;
    for (U i = 0; i < 2; i++)
        CHECK(ReadFile(GetStdHandle(-10), input + i, 1, &n, 0) && n == 1, 1);
    set = SetupDiGetClassDevsW(class_id, 0, 0, 18);
    CHECK(set && set != (H)-1 && SetupDiEnumDeviceInterfaces(set, 0, class_id, 0, &face), 2);
    CHECK(same_guid(face.id, class_id), 8);
    CHECK(SetupDiGetDeviceInterfaceDetailW(set, &face, &detail, sizeof detail, &n, &node), 3);
    verify(input[0]);
    if (input[1] != 255) {
        H h = CreateFileW(detail.path, 0xc0000000u, 0, 0, 3, 0, 0);
        CHECK(h && h != (H)-1, 4);
        U update = input[1];
        CHECK(WriteFile(h, &update, 4, &n, 0) && n == 4, 5);
        verify(update);
        CHECK(CloseHandle(h), 6);
        verify(update);
    }
    CHECK(SetupDiDestroyDeviceInfoList(set), 7);
    ExitProcess(0);
}
