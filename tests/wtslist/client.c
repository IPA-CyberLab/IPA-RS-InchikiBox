// Runtime-only. Check visibility, independent A/W snapshots and the
// distinction between a remote station and its current connection state.
#include "../wtsself/imports.h"
typedef struct {
    D id;
    void *name;
    D state;
} Session;
_Static_assert(sizeof(Session) == 24, "WTS_SESSION_INFO");
API int WTSEnumerateSessionsW(Q, D, D, Session **, D *);
API int WTSEnumerateSessionsA(Q, D, D, Session **, D *);
API D WTSGetActiveConsoleSessionId(void);
API int GetSystemMetrics(int);
API const W *GetCommandLineW(void);
API Q GetCurrentProcess(void);
API int CloseHandle(Q);
API int OpenProcessToken(Q, D, Q *);
API int GetTokenInformation(Q, D, void *, D, D *);
API void Sleep(D);
static D scalar(D kind) {
    D bytes;
    void *value;
    CHECK(WTSQuerySessionInformationW(0, -1, kind, &value, &bytes), 12);
    CHECK(bytes == (kind == 29 ? 1 : 4), 27);
    D result = kind == 29 ? *(unsigned char *)value : *(D *)value;
    WTSFreeMemory(value);
    return result;
}
static void test_list(D id, D remote, D state) {
    Session *a = 0, *w = 0;
    D count = 37;
    CHECK(!WTSEnumerateSessionsA(0, 0, 0, &a, &count) && GetLastError() == 87, 13);
    CHECK(!WTSEnumerateSessionsW(0, 1, 1, &w, &count) && GetLastError() == 87, 14);
    CHECK(!WTSEnumerateSessionsA(1, 0, 1, &a, &count) && GetLastError() == 50, 15);
    CHECK(!WTSEnumerateSessionsW(0, 0, 1, &w, 0) && GetLastError() == 87, 16);
    CHECK(!a && !w && count == 37, 17);
    CHECK(WTSEnumerateSessionsA(0, 0, 1, &a, &count) && count == 1 && a, 18);
    CHECK(WTSEnumerateSessionsW(0, 0, 1, &w, &count) && count == 1 && w && w != a, 19);
    CHECK(a->id == id && w->id == id && a->state == state && w->state == state, 20);
    WTSFreeMemory(w->name);
    CHECK(GetLastError() == 6, 21);
    void *name;
    D bytes;
    const W *label = remote ? L"IB-Remote#1" : L"Console";
    CHECK(WTSQuerySessionInformationA(0, id, 6, &name, &bytes), 22);
    CHECK(bytes == (remote ? 12 : 8), 23);
    for (D i = 0; i < bytes; ++i)
        CHECK(((char *)name)[i] == label[i] && ((char *)a->name)[i] == label[i] &&
                  ((W *)w->name)[i] == label[i],
              24);
    WTSFreeMemory(a);
    WTSFreeMemory(name);
    CHECK(((W *)w->name)[0] == label[0], 25);
    WTSFreeMemory(w);
    if (remote)
        CHECK(!WTSQuerySessionInformationA(0, id, 16, &name, &bytes) && GetLastError() == 50, 26);
}
void start(void) {
    const W *last = GetCommandLineW();
    while (last[1])
        last++;
    D remote = *last == 'R' || *last == 'D', state = *last == 'D' ? 4 : 0;
    CHECK(!!GetSystemMetrics(0x1000) == remote, 1);
    D id;
    CHECK(ProcessIdToSessionId(GetCurrentProcessId(), &id) && id == 1, 2);
    CHECK(WTSGetActiveConsoleSessionId() == (remote ? ~0u : id), 3);
    CHECK(scalar(29) == remote && scalar(4) == id, 4);
    Q token;
    D session = 17, bytes;
    CHECK(OpenProcessToken(GetCurrentProcess(), 8, &token), 5);
    CHECK(!GetTokenInformation(token, 12, &session, 3, &bytes) && GetLastError() == 122 &&
              bytes == 4 && session == 17,
          6);
    CHECK(GetTokenInformation(token, 12, &session, 4, &bytes) && session == id && bytes == 4, 7);
    CHECK(CloseHandle(token), 8);
    // No GetMessage loop. The broker still consumes an initial attachment.
    for (D i = 0; i < 100 && scalar(8) != state; ++i)
        Sleep(5);
    CHECK(scalar(8) == state, 9);
    test_list(id, remote, state);
    if (remote)
        ExitProcess(0);
    append("console,");
    number(id);
    finish(0);
}
