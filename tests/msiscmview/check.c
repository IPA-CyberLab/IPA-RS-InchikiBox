// Our MSI action checks a private catalog via documented service APIs.
// The launcher runs the network host in a separate PE of the other ISA.
#include "../services/winsvc.h"
typedef struct {
    D type, start, error;
    W *image, *group;
    D tag;
    W *dependencies, *account, *display;
} Config;
_Static_assert(sizeof(Config) == 64, "QUERY_SERVICE_CONFIGW");
API D MsiGetPropertyW(D, const W *, W *, D *);
API D MsiSetPropertyW(D, const W *, const W *);
API int QueryServiceConfigW(H, Config *, D, D *);
API int QueryServiceConfig2W(H, D, void *, D, D *);
API int ChangeServiceConfig2W(H, D, void *);
API int DeleteService(H);
API D GetCurrentProcessId(void);
static volatile const unsigned char pad[8192] = {[8191] = 87};
static int attached;
int __stdcall DllMain(void *module, D reason, void *reserved) {
    (void)reserved;
    if (reason == 1)
        attached = module && pad[8191] == 87;
    if (!reason)
        attached = 0;
    return reason != 1 || attached;
}
static int same(const W *a, const W *b) {
    if (!a || !b)
        return 0;
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static int verify(H manager, const W *name, D *peer) {
    H status_only = OpenServiceW(manager, name, 4);
    D n = 0;
    if (!status_only || QueryServiceConfigW(status_only, 0, 0, &n) || GetLastError() != 5 ||
        !CloseServiceHandle(status_only))
        return 0;
    H item = OpenServiceW(manager, name, 0xf01ff);
    if (!item)
        return 0;
    union {
        Config cfg;
        unsigned char bytes[512];
    } data;
    Config *c = &data.cfg;
    if (QueryServiceConfigW(item, 0, 0, &n) || GetLastError() != 122 ||
        n < sizeof(*c) || n > sizeof(data) || !QueryServiceConfigW(item, c, n, &n) ||
        c->type != 32 || c->start != 2 || c->error != 1 || !c->image || !c->image[0] ||
        !same(c->display, name) || !same(c->account, L"LocalSystem"))
        return 0;
    W *description = (W *)1;
    if (!QueryServiceConfig2W(item, 1, &description, sizeof(description), &n) || description)
        return 0;
    D delay = 99;
    if (QueryServiceConfig2W(item, 3, &delay, 3, &n) || GetLastError() != 122 ||
        n != 4 || delay != 99 || !QueryServiceConfig2W(item, 3, &delay, 4, &n) || delay)
        return 0;
    Process p;
    if (!QueryServiceStatusEx(item, 0, &p, sizeof(p), &n) || !p.pid ||
        p.pid == GetCurrentProcessId() || (*peer && p.pid != *peer) || p.status.state != 4)
        return 0;
    *peer = p.pid;
    // The private handles cannot cross into the live control channel.
    Status status;
    description = L"blocked";
    if (ControlService(item, 1, &status) || GetLastError() != 5 ||
        StartServiceW(item, 0, 0) || GetLastError() != 5 ||
        DeleteService(item) || GetLastError() != 5 ||
        ChangeServiceConfig2W(item, 1, &description) || GetLastError() != 5 ||
        !QueryServiceStatus(item, &status) || status.state != 4 ||
        !QueryServiceConfig2W(item, 1, &description, sizeof(description), &n) || description)
        return 0;
    return CloseServiceHandle(item) && !QueryServiceStatus(item, &status) && GetLastError() == 6;
}
__declspec(dllexport) D __stdcall Check(D session) {
    static const W *const keys[] = {L"NEEDDNS", L"NEEDROUTE", L"NEEDPROFILE", L"NEEDPROXY"};
    if (!attached || !session)
        return 1603;
#ifdef ASSIGNMENT_TEST
    W flag[4];
    D length = 4;
    if (MsiGetPropertyW(session, L"Privileged", flag, &length) || length > 1 ||
        (length && (flag[0] != '1' || flag[1])) ||
        MsiSetPropertyW(session, L"Privileged", length ? L"" : L"1") != 5 ||
        MsiSetPropertyW(session, L"ASSIGNED", length ? L"1" : L"0"))
        return 1603;
#endif
    H manager = OpenSCManagerW(0, 0, 0xf003f);
    if (!manager)
        return 1603;
    D peer = 0;
    for (D i = 0; i < 4; i++) {
        W name[64];
        D size = 64;
        if (MsiGetPropertyW(session, keys[i], name, &size) || !size || size >= 64 ||
            !verify(manager, name, &peer))
            return 1603;
    }
    return CloseServiceHandle(manager) && !MsiSetPropertyW(session, L"ALLREADY", L"1") ? 0 : 1603;
}
