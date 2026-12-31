// Local information sets and a private, absent instance. Never enumerate
// the host device tree or open a host device handle on the reference OS.
#include "../setupedit/edit.h"
typedef U D;
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
static const B none[16];
static ListW wide;
static ListA narrow;
static void result(int ok) {
    U status = ok ? 0 : GetLastError();
    if (pos)
        append(",");
    number(status);
}
static void inspect(H s, const B *expected) {
    CHECK(s && s != (H)-1, 1);
    Entry item = {.size = 32};
    wide.machine = narrow.machine = (H)-1;
    narrow.name[0] = wide.name[0] = 3;
    narrow.size = sizeof narrow;
    wide.size = sizeof wide;
    result(SetupDiGetDeviceInfoListDetailA(s, &narrow));
    result(SetupDiGetDeviceInfoListDetailW(s, &wide));
    CHECK(!narrow.machine && !wide.machine && !wide.name[0] && !narrow.name[0] &&
              same_guid(expected, narrow.id) && same_guid(expected, wide.id),
          2);
    wide.size -= 8;
    narrow.size -= 4;
    result(SetupDiGetDeviceInfoListDetailA(s, &narrow));
    result(SetupDiGetDeviceInfoListDetailW(s, &wide));
    result(SetupDiGetSelectedDevice(s, &item));
    result(SetupDiOpenDeviceInfoW(s, TEST_INSTANCE_W, 0, 0, &item));
    result(SetupDiOpenDeviceInfoA(s, TEST_INSTANCE_A, 0, 0, 0));
    result(SetupDiOpenDeviceInterfaceW(s, TEST_PATH_W, 1, &item));
    result(SetupDiOpenDeviceInterfaceA(s, TEST_PATH_A, 0, 0));
    result(SetupDiEnumDeviceInfo(s, 0, &item));
    result(SetupDiDestroyDeviceInfoList(s));
}
void start(void) {
    inspect(SetupDiCreateDeviceInfoListExW(0, 0, 0, 0), none);
    inspect(SetupDiCreateDeviceInfoListExA(class_id, 0, 0, 0), class_id);
    finish(0);
}
