// Immediate action in an in-house test package. Look up the names on
// every call and require live answers from the session's service manager.
#include "../services/winsvc.h"
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiGetPropertyW(D, const W *, W *, D *);
static const W *const keys[] = {L"NEEDDNS", L"NEEDROUTE", L"NEEDPROFILE", L"NEEDPROXY"};
static volatile int active;
// Exercise two regular FAT streams in one MSI (the DLL and the cabinet).
static const volatile unsigned char payload[8192] = {[8191] = 111};
int __stdcall DllMain(void *module, D reason, void *reserved) {
    (void)reserved;
    if (!module)
        return 0;
    if (reason == 1)
        active = payload[8191] == 111;
    else if (!reason)
        active = 0;
    return reason != 1 || active;
}
static int ready(H manager, const W *name) {
    if (OpenServiceW(manager, name, 0x14) || GetLastError() != 5)
        return 0;
    H item = OpenServiceW(manager, name, 4);
    if (!item)
        return 0;
    Status basic;
    Process extended;
    D need = 0;
    int running = QueryServiceStatus(item, &basic) && basic.state == 4 &&
                  !QueryServiceStatusEx(item, 0, 0, 0, &need) && need == sizeof(extended) &&
                  GetLastError() == 122 && QueryServiceStatusEx(item, 0, &extended, need, &need) &&
                  extended.pid && extended.status.type == basic.type &&
                  extended.status.state == basic.state;
    if (!CloseServiceHandle(item) || QueryServiceStatus(item, &basic) || GetLastError() != 6)
        return 0;
    return running;
}
__declspec(dllexport) D __stdcall Check(D session) {
    if (!active || !session)
        return 1603;
    if (OpenSCManagerW(0, 0, 3) || GetLastError() != 5)
        return 1603;
    H manager = OpenSCManagerW(0, 0, 1);
    if (!manager)
        return 1603;
    D i = 0;
    for (; i < sizeof(keys) / sizeof(*keys); i++) {
        W name[64];
        D length = 64;
        if (MsiGetPropertyW(session, keys[i], name, &length) || !length || length >= 64 ||
            !ready(manager, name))
            break;
    }
    if (!CloseServiceHandle(manager) || i != sizeof(keys) / sizeof(*keys))
        return 1603;
    return MsiSetPropertyW(session, L"ALLREADY", L"1") ? 1603 : 0;
}
