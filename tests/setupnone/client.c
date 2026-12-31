// No device opens. Only explicitly empty sets and our private uninstalled
// class on the comparison systems. Do not print device information.
#include "../setupdev/api.h"
typedef U D;
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
static void emit(int ok) {
    U code = ok ? 0 : GetLastError();
    append(",");
    number(code);
}
static void inspect(H set) {
    if (pos)
        append("/");
    CHECK(set && set != (H)-1, 10);
    B out[16] = {0};
    Entry device = {.size = sizeof(Entry)}, interface = {.size = sizeof(Entry)};
    int associated = SetupDiGetDeviceInfoListClass(set, out);
    number(associated ? 0 : GetLastError());
    append(",");
    number(associated && same_guid(out, class_id));
    emit(SetupDiEnumDeviceInfo(set, 0, &device));
    emit(SetupDiEnumDeviceInterfaces(set, 0, class_id, 0, &interface));
    emit(SetupDiDestroyDeviceInfoList(set));
}
void start(void) {
    inspect(SetupDiCreateDeviceInfoList(0, 0));
    inspect(SetupDiCreateDeviceInfoList(class_id, 0));
    inspect(SetupDiGetClassDevsW(class_id, 0, 0, 2));
    inspect(SetupDiGetClassDevsA(class_id, 0, 0, 2));
    inspect(SetupDiGetClassDevsW(class_id, 0, 0, 18));
    inspect(SetupDiGetClassDevsA(class_id, 0, 0, 18));
    finish(0);
}
