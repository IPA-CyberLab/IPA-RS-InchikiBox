// Runtime-only negative cases and local identity. No host reference run.
#include "../wtsself/imports.h"
API int GetComputerNameW(W *, D *);
API int GetUserNameW(W *, D *);
API Q GetProcessHeap(void);
API void *HeapAlloc(Q, D, Q);
API int HeapFree(Q, D, void *);
static void check_name(D id, D kind) {
    W label[32];
    D length = 32;
    if (kind == 5) {
        CHECK(GetUserNameW(label, &length) && length == 6, 10);
    } else {
        CHECK(GetComputerNameW(label, &length) && length == 15, 11);
        ++length;
    }
    void *wide, *narrow;
    D bytes;
    CHECK(WTSQuerySessionInformationW(0, -1, kind, &wide, &bytes) && bytes == length * 2, 12);
    CHECK(WTSQuerySessionInformationA(0, id, kind, &narrow, &bytes) && bytes == length, 13);
    CHECK(wide && narrow && wide != narrow && label[length - 1] == 0, 14);
    for (D i = 0; i < length; i++)
        CHECK(((W *)wide)[i] == label[i] && ((unsigned char *)narrow)[i] == label[i], 15);
    WTSFreeMemory(narrow);
    CHECK(((W *)wide)[0] == label[0], 16);
    WTSFreeMemory(wide);
}
void start(void) {
    D id, pid = GetCurrentProcessId(), bytes = 71;
    CHECK(ProcessIdToSessionId(pid, &id) && id == 1, 1);
    CHECK(!ProcessIdToSessionId(pid + 4, &bytes) && GetLastError() == 87 && bytes == 71, 2);
    CHECK(!ProcessIdToSessionId(0, &bytes) && GetLastError() == 87 && bytes == 71, 3);
    CHECK(!ProcessIdToSessionId(pid + 1, &bytes) && GetLastError() == 87 && bytes == 71, 4);
    CHECK(!ProcessIdToSessionId(pid, 0) && GetLastError() == 87, 5);
    void *p = 0;
    CHECK(!WTSQuerySessionInformationW(1, id, 4, &p, &bytes) && GetLastError() == 50, 6);
    CHECK(!WTSQuerySessionInformationA(0, id - 1, 5, &p, &bytes) && GetLastError() == 7022, 7);
    CHECK(!WTSQuerySessionInformationW(0, id + 1, 7, &p, &bytes) && GetLastError() == 7022, 8);
    CHECK(!WTSQuerySessionInformationA(0, id, 0xffff, &p, &bytes) && GetLastError() == 50, 9);
    CHECK(!p && bytes == 71, 17);
    CHECK(!WTSQuerySessionInformationW(0, -1, 4, 0, &bytes) && GetLastError() == 87, 18);
    CHECK(!WTSQuerySessionInformationA(0, -1, 4, &p, 0) && GetLastError() == 87, 19);
    Q heap = GetProcessHeap();
    p = HeapAlloc(heap, 0, 4);
    CHECK(p, 20);
    *(D *)p = 71;
    WTSFreeMemory(p);
    CHECK(GetLastError() == 6 && *(D *)p == 71 && HeapFree(heap, 0, p), 21);
    CHECK(WTSQuerySessionInformationA(0, id, 4, &p, &bytes), 22);
    CHECK(!HeapFree(heap, 0, p) && *(D *)p == id, 23);
    WTSFreeMemory(p);
    WTSFreeMemory(p);
    CHECK(GetLastError() == 6, 24);
    D rounds = 0;
    for (; rounds < 132; ++rounds) {
        check_name(id, 5);
        check_name(id, 7);
    }
    append("names,scope,heap,");
    number(rounds * 4);
    finish(0);
}
