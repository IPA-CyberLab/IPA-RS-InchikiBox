#include "../wsa/api.h"
API D GetLastError(void);
API H GetStdHandle(D);
API int WriteFile(H, const void *, D, D *, void *);
API int ReadFile(H, void *, D, D *, void *);
API H CreateFileMappingW(H, void *, D, D, D, const W *);
API H OpenFileMappingW(D, int, const W *);
API void *MapViewOfFile(H, D, D, D, S);
API int UnmapViewOfFile(const void *);
API H CreateWaitableTimerW(void *, int, const W *);
API H OpenWaitableTimerW(D, int, const W *);
API H CreateFileW(const W *, D, D, void *, D, D, H);
API D MsiInstallProductW(const W *, const W *);
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiGetPropertyW(D, const W *, W *, D *);
enum { SessionCount = 4, TagBytes = 8, CommonPort = 41712, PrivatePort = 41720 };
// Each broker has an identically named directory mapping. Other mappings
// and timers are tagged, including one whose name belongs to a live peer.
static const W *tag_name(B id, W kind) {
    static W name[] = L"IB_Scope_0-A";
    name[9] = id;
    name[11] = kind;
    return name;
}
static int valid_id(B id) {
    return id >= 'A' && id < 'A' + SessionCount;
}
static B adjacent(B id) {
    return id == 'A' + SessionCount - 1 ? 'A' : id + 1;
}
