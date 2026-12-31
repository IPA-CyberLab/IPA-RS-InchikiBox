// An app with one open information set observes all updates. It never
// installs a driver, touches the host registry or enumerates host devices.
#include "../ifacekeys/properties.h"
#include "custom.h"
API H GetStdHandle(U);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int CloseHandle(H);
static H set;
static Entry face = {.size = sizeof face};
static struct {
    U cb;
    W path[128];
} details = {.cb = 8};
static int same_bytes(const void *a, const void *b, U n) {
    for (U i = 0; i < n; ++i)
        if (((const B *)a)[i] != ((const B *)b)[i])
            return 0;
    return 1;
}
static void inspect_keys(InterfaceKey *keys, U n, U value) {
    U flags = 0;
    for (U i = 0; i < n; i++) {
        InterfaceKey *k = keys + i;
        if (same_guid((const B *)k, (const B *)&enabled))
            flags |= k->id == 3 ? 1 : k->id == 4 ? 2 : 0;
        else if (same_bytes(k, &title_key, sizeof *k))
            flags |= 4;
        else if (same_bytes(k, &number_key, sizeof *k))
            flags |= 8;
    }
    CHECK(flags == (value ? 15U : 7U), 11);
}
static void inspect_value(const InterfaceKey *key, const void *expect, U size, U type) {
    B data[40];
    U used = 0, received = 0;
    CHECK(!SetupDiGetDeviceInterfacePropertyW(set, &face, key, &received, 0, 0, &used, 0) &&
              GetLastError() == 122 && used == size && used < sizeof data,
          12);
    data[size] = 75;
    CHECK(SetupDiGetDeviceInterfacePropertyW(set, &face, key, &received, data, size, &used, 0) &&
              received == type && used == size && same_bytes(data, expect, size) &&
              data[size] == 75,
          13);
    received = 0;
    data[0] = 0;
    CHECK(!CM_Get_Device_Interface_PropertyW(details.path, key, &received, data, &used, 0) &&
              received == type && used == size && same_bytes(data, expect, size) &&
              data[size] == 75,
          14);
}
static void inspect(U value) {
    InterfaceKey list[4];
    U needed = 0, wanted = value ? 4 : 3;
    CHECK(!SetupDiGetDeviceInterfacePropertyKeys(set, &face, 0, 0, &needed, 0) &&
              GetLastError() == 122 && needed == wanted,
          5);
    CHECK(SetupDiGetDeviceInterfacePropertyKeys(set, &face, list, 4, &needed, 0) &&
              needed == wanted,
          6);
    inspect_keys(list, needed, value);
    list[0].id = 0;
    needed = 4;
    CHECK(!CM_Get_Device_Interface_Property_KeysW(details.path, list, &needed, 0) &&
              needed == wanted,
          7);
    inspect_keys(list, needed, value);
    inspect_value(&title_key, title_text, sizeof title_text, 18);
    if (value)
        inspect_value(&number_key, &value, 4, 7);
    else {
        U type = 0;
        CHECK(
            !SetupDiGetDeviceInterfacePropertyW(set, &face, &number_key, &type, 0, 0, &needed, 0) &&
                GetLastError() == 1168,
            8);
        needed = 0;
        CHECK(CM_Get_Device_Interface_PropertyW(details.path, &number_key, &type, 0, &needed, 0) ==
                  37,
              9);
    }
}
void start(void) {
    U value = 0, offset = 0, n;
    while (offset < 4) {
        CHECK(ReadFile(GetStdHandle(-10), (B *)&value + offset, 4 - offset, &n, 0) && n &&
                  n <= 4 - offset,
              1);
        offset += n;
    }
    CHECK(value && value != 17 && value != ~0u, 2);
    set = SetupDiGetClassDevsW(class_id, 0, 0, 18);
    CHECK(set && set != (H)-1 && SetupDiEnumDeviceInterfaces(set, 0, class_id, 0, &face), 3);
    CHECK(SetupDiGetDeviceInterfaceDetailW(set, &face, &details, sizeof details, &n, 0), 4);
    inspect(17);
    H h = CreateFileW(details.path, 0xc0000000u, 0, 0, 3, 0, 0);
    CHECK(h && h != (H)-1, 15);
    for (U i = 0; i < 3; i++) {
        U update = i == 0 ? value : i == 1 ? 0 : ~value;
        CHECK(WriteFile(h, &update, 4, &n, 0) && n == 4, 16);
        inspect(update);
    }
    CHECK(CloseHandle(h), 17);
    inspect(~value);
    CHECK(SetupDiDestroyDeviceInfoList(set), 18);
    ExitProcess(0);
}
