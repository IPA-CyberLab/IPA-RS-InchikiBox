// Only for the synthetic PnP bus. No host device is queried.
#include "properties.h"
API void SetLastError(U);
API int SetupDiGetDevicePropertyW(H, Entry *, const InterfaceKey *, U *, B *, U, U *, U);
static const InterfaceKey endpoint = INTERFACE_KEY(4), unnamed = INTERFACE_KEY(2);
static const InterfaceKey device_class = {
    0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}, 10};
static H set;
static Entry face = {.size = 32}, node = {.size = 32};
static struct {
    U cb;
    W path[128];
} details = {.cb = 8};
static InterfaceKey list[3];
static B buf[20];
static void keys(void) {
    CHECK(same_guid((const B *)&list[0], (const B *)&enabled) &&
              same_guid((const B *)&list[1], (const B *)&enabled),
          10);
    CHECK((list[0].id == 3 && list[1].id == 4) || (list[0].id == 4 && list[1].id == 3), 11);
    CHECK(list[2].id == 0x3142, 12);
    list[0].id = list[1].id = 77;
}
static void verify(const InterfaceKey *key, U expected, U bytes) {
    U type = 0, n = 0;
    CHECK(!SetupDiGetDeviceInterfacePropertyW(set, &face, key, &type, 0, 0, &n, 0) &&
              GetLastError() == 122 && n == bytes,
          20);
    buf[0] = buf[bytes - 1] = buf[bytes] = 0x42;
    CHECK(!SetupDiGetDeviceInterfacePropertyW(set, &face, key, &type, buf, bytes - 1, &n, 0) &&
              GetLastError() == 122 && n == bytes && buf[0] == 0x42 && buf[bytes - 1] == 0x42,
          21);
    CHECK(SetupDiGetDeviceInterfacePropertyW(set, &face, key, &type, buf, bytes, &n, 0) &&
              n == bytes && type == expected && buf[bytes] == 0x42,
          22);
    CHECK(bytes == 1 ? buf[0] == 0xff : same_guid(buf, class_id), 23);
    CHECK(SetupDiGetDeviceInterfacePropertyW(set, &face, key, &type, buf, bytes, 0, 0), 24);
    type = n = 0;
    SetLastError(0x441);
    CHECK(CM_Get_Device_Interface_PropertyW(details.path, key, &type, 0, &n, 0) == 26 && n == bytes,
          25);
    buf[0] = buf[bytes - 1] = 0x33;
    n = bytes - 1;
    CHECK(CM_Get_Device_Interface_PropertyW(details.path, key, &type, buf, &n, 0) == 26 &&
              n == bytes && buf[0] == 0x33 && buf[bytes - 1] == 0x33,
          26);
    CHECK(!CM_Get_Device_Interface_PropertyW(details.path, key, &type, buf, &n, 0) && n == bytes &&
              type == expected && buf[bytes] == 0x42,
          27);
    CHECK(bytes == 1 ? buf[0] == 0xff : same_guid(buf, class_id), 28);
    CHECK(GetLastError() == 0x441, 29);
}
static void invalid(void) {
    U n = 0, type = 0;
    CHECK(!SetupDiGetDeviceInterfacePropertyW(set, &node, &enabled, &type, buf, 1, &n, 0) &&
              GetLastError() == 87,
          30);
    CHECK(!SetupDiGetDeviceInterfacePropertyKeys(set, &face, 0, 0, &n, 1) && GetLastError() == 1004,
          31);
    CHECK(!SetupDiGetDeviceInterfacePropertyKeys(set, &face, 0, 1, &n, 0) && GetLastError() == 1784,
          32);
    CHECK(!SetupDiGetDeviceInterfacePropertyW(set, &face, &enabled, 0, buf, 1, &n, 0) &&
              GetLastError() == 87,
          33);
    CHECK(!SetupDiGetDeviceInterfacePropertyW(set, &face, &enabled, &type, buf, 1, &n, 2) &&
              GetLastError() == 1004,
          34);
    CHECK(!SetupDiGetDeviceInterfacePropertyW(set, &face, &unnamed, &type, buf, 1, &n, 0) &&
              GetLastError() == 1168,
          35);
    CHECK(!SetupDiGetDeviceInterfacePropertyW(set, &face, &device_class, &type, buf, 16, &n, 0) &&
              GetLastError() == 1168,
          36);
    CHECK(!SetupDiGetDevicePropertyW(set, &node, &endpoint, &type, buf, 16, &n, 0) &&
              GetLastError() == 1168,
          37);
    CHECK(SetupDiGetDevicePropertyW(set, &node, &device_class, &type, buf, 16, &n, 0) &&
              type == 13 && !same_guid(buf, class_id),
          38);
    n = 1;
    CHECK(CM_Get_Device_Interface_Property_KeysW(details.path, 0, &n, 0) == 3, 39);
    CHECK(CM_Get_Device_Interface_Property_KeysW(details.path, list, &n, 2) == 4, 40);
    CHECK(CM_Get_Device_Interface_PropertyW(details.path, 0, &type, buf, &n, 0) == 3, 41);
    CHECK(CM_Get_Device_Interface_PropertyW(details.path, &unnamed, &type, buf, &n, 0) == 37, 42);
    CHECK(CM_Get_Device_Interface_PropertyW(details.path, &device_class, &type, buf, &n, 0) == 37,
          43);
    CHECK(CM_Get_Device_Interface_PropertyW(details.path, &enabled, &type, buf, &n, 1) == 4, 44);
    W saved = details.path[1];
    details.path[1] = '?';
    CHECK(CM_Get_Device_Interface_Property_KeysW(details.path, list, &n, 0) == 55, 45);
    details.path[1] = saved;
    H other = SetupDiGetClassDevsW(class_id, 0, 0, 18);
    CHECK(other && other != (H)-1 &&
              !SetupDiGetDeviceInterfacePropertyKeys(other, &face, list, 2, &n, 0) &&
              GetLastError() == 87 && SetupDiDestroyDeviceInfoList(other),
          46);
}
void start(void) {
    set = SetupDiGetClassDevsW(class_id, 0, 0, 18);
    CHECK(set && set != (H)-1 && SetupDiEnumDeviceInterfaces(set, 0, class_id, 0, &face), 1);
    CHECK((face.value & 1) && same_guid(face.id, class_id), 2);
    U n = 0;
    CHECK(SetupDiGetDeviceInterfaceDetailW(set, &face, &details, sizeof details, &n, &node) &&
              n >= 16 && n <= sizeof details && details.path[(n - 4) / 2 - 1] == 0,
          3);
    list[2].id = 0x3142;
    list[0].id = list[1].id = 77;
    CHECK(!SetupDiGetDeviceInterfacePropertyKeys(set, &face, 0, 0, &n, 0) &&
              GetLastError() == 122 && n == 2,
          4);
    CHECK(!SetupDiGetDeviceInterfacePropertyKeys(set, &face, list, 1, &n, 0) &&
              GetLastError() == 122 && n == 2 && list[0].id == 77 && list[1].id == 77,
          5);
    CHECK(SetupDiGetDeviceInterfacePropertyKeys(set, &face, list, 3, &n, 0) && n == 2, 6);
    keys();
    n = 0;
    CHECK(CM_Get_Device_Interface_Property_KeysW(details.path, 0, &n, 0) == 26 && n == 2, 7);
    n = 1;
    CHECK(CM_Get_Device_Interface_Property_KeysW(details.path, list, &n, 0) == 26 && n == 2 &&
              list[0].id == 77 && list[1].id == 77,
          8);
    CHECK(!CM_Get_Device_Interface_Property_KeysW(details.path, list, &n, 0) && n == 2, 9);
    keys();
    for (U i = 0; details.path[i]; ++i)
        if (details.path[i] >= 'A' && details.path[i] <= 'Z')
            details.path[i] += 32;
    verify(&enabled, 17, 1);
    verify(&endpoint, 13, 16);
    invalid();
    CHECK(SetupDiDestroyDeviceInfoList(set), 50);
    CHECK(!SetupDiGetDeviceInterfacePropertyKeys(set, &face, list, 2, &n, 0) && GetLastError() == 6,
          51);
    CHECK(!CM_Get_Device_Interface_Property_KeysW(details.path, list, &n, 0) && n == 2, 52);
    ExitProcess(0);
}
