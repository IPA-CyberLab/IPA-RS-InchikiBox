// Only the isolated virtual station runs this PE. Share virtual PIDs
// through a page-file mapping and compare both rows without printing IDs.
#include "../wsa/api.h"
API D GetExtendedUdpTable(void *, D *, int, D, D, D);
API D GetCurrentProcessId(void);
API H CreateFileMappingW(H, H, D, D, D, const W *);
API H MapViewOfFile(H, D, D, D, S);
API int UnmapViewOfFile(const void *);
typedef struct {
    W family, port;
    D flow;
    B ip[16];
    D scope;
} Addr6;
typedef struct {
    D ip, port, owner;
} Row;
typedef struct {
    B ip[16];
    D scope, port, owner;
} Row6;
_Static_assert(sizeof(Addr6) == 28 && sizeof(Row6) == 28 && sizeof(Row) == 12, "LLP64 UDP");
static struct {
    D count;
    Row rows[3];
} v4;
static struct {
    D count;
    Row6 rows[3];
} v6;
static D own;
static S bound(D family, W port, D any) {
    S fd = socket(family, 2, 17);
    CHECK(fd != BAD, 3);
    if (family == 2) {
        Addr addr = local(port);
        if (any)
            addr.ip = 0;
        CHECK(!bind(fd, &addr, sizeof addr), 4);
    } else {
        Addr6 addr = {23, htons(port), 0, {0}, 0};
        addr.ip[15] = !any;
        CHECK(!bind(fd, (const Addr *)&addr, sizeof addr), 5);
    }
    return fd;
}
static void lists(D low, D high) {
    D n = 0;
    CHECK(GetExtendedUdpTable(0, &n, 1, 2, 1, 0) == 122 && n == 28, 6);
    v4.count = 117;
    v4.rows[0].owner = 57;
    n--;
    CHECK(GetExtendedUdpTable(&v4, &n, 1, 2, 1, 0) == 122 && n == 28 && v4.count == 117 &&
              v4.rows[0].owner == 57,
          7);
    v4.rows[2].ip = 717;
    CHECK(!GetExtendedUdpTable(&v4, &n, 1, 2, 1, 0) && v4.count == 2 && v4.rows[2].ip == 717, 8);
    for (D i = 0; i < 2; i++)
        CHECK(v4.rows[i].ip == local(0).ip && v4.rows[i].port == htons(40959 + i) &&
                  v4.rows[i].owner == (i ? high : low),
              9);
    n = 0;
    CHECK(GetExtendedUdpTable(0, &n, 1, 23, 1, 0) == 122 && n == 60, 10);
    v6.rows[2].ip[0] = 77;
    CHECK(!GetExtendedUdpTable(&v6, &n, 1, 23, 1, 0) && v6.count == 2 && v6.rows[2].ip[0] == 77,
          11);
    for (D k = 0; k < 16; ++k)
        CHECK(!v6.rows[0].ip[k] && v6.rows[1].ip[k] == (k == 15), 12);
    CHECK(!v6.rows[0].scope && !v6.rows[1].scope && v6.rows[0].port == htons(40960) &&
              v6.rows[1].port == htons(40959) && v6.rows[0].owner == high &&
              v6.rows[1].owner == low,
          13);
    D basic[14];
    n = 20;
    basic[5] = 57;
    CHECK(!GetExtendedUdpTable(basic, &n, 1, 2, 0, 0) && basic[0] == 2 && basic[1] == local(0).ip &&
              basic[2] == htons(40959) && basic[4] == htons(40960) && basic[5] == 57,
          14);
    n = 52;
    basic[13] = 71;
    CHECK(!GetExtendedUdpTable(basic, &n, 1, 23, 0, 0) && basic[0] == 2 && !basic[5] &&
              basic[6] == htons(40960) && basic[12] == htons(40959) && basic[13] == 71,
          15);
}
static void single(void) {
    S unbound = socket(2, 2, 17), stream = socket(2, 1, 6);
    Addr local4 = local(40960);
    CHECK(unbound != BAD && stream != BAD && !bind(stream, &local4, 16), 16);
    D n = 4;
    CHECK(!GetExtendedUdpTable(&v4, &n, 0, 2, 1, 0) && !v4.count, 17);
    S a = bound(2, 40960, 0), b = bound(23, 40959, 0);
    CHECK(GetExtendedUdpTable(0, &n, 1, 2, 1, 0) == 122 && n == 16, 18);
    S c = bound(2, 40959, 0), d = bound(23, 40960, 1);
    CHECK(GetExtendedUdpTable(&v4, &n, 1, 2, 1, 0) == 122 && n == 28 && !v4.count, 19);
    lists(own, own);
    CHECK(!GetExtendedUdpTable(&v4, &n, 0, 2, 1, 0) && v4.rows[0].port == htons(40960), 20);
    v4.count = 17;
    CHECK(GetExtendedUdpTable(&v4, &n, 1, 2, 2, 0) == 50 && v4.count == 17 && n == 28, 21);
    CHECK(GetExtendedUdpTable(&v4, 0, 1, 2, 1, 0) == 87 && v4.count == 17, 22);
    CHECK(!closesocket(a) && !closesocket(b) && !closesocket(c) && !closesocket(d) &&
              !closesocket(unbound) && !closesocket(stream),
          23);
    n = 4;
    CHECK(!GetExtendedUdpTable(&v4, &n, 1, 2, 1, 0) && !v4.count, 24);
    CHECK(!GetExtendedUdpTable(&v6, &n, 1, 23, 1, 0) && !v6.count, 25);
}
static void together(D high) {
    S v = bound(2, 40959 + high, 0), w = bound(23, 40959 + high, high);
    H a = CreateEventW(0, 1, 0, L"IBReadyLo"), b = CreateEventW(0, 1, 0, L"IBReadyHi");
    H c = CreateEventW(0, 1, 0, L"IBDoneLo"), d = CreateEventW(0, 1, 0, L"IBDoneHi");
    H mapping = CreateFileMappingW((H)BAD, 0, 4, 0, 4096, L"IBUdpProcesses");
    volatile D *pids = MapViewOfFile(mapping, 2, 0, 0, 0);
    CHECK(mapping && pids, 30);
    pids[high] = own;
    CHECK(a && b && c && d && SetEvent(high ? b : a), 26);
    CHECK(!WaitForSingleObject(high ? a : b, 4000), 27);
    CHECK(pids[high] == own && pids[!high] && pids[!high] != own, 31);
    lists(pids[0], pids[1]);
    CHECK(SetEvent(high ? d : c) && !WaitForSingleObject(high ? c : d, 4000), 28);
    CHECK(UnmapViewOfFile((const void *)pids) && CloseHandle(mapping), 32);
    CHECK(!closesocket(v) && !closesocket(w) && CloseHandle(a) && CloseHandle(b) &&
              CloseHandle(c) && CloseHandle(d),
          29);
}
void start(void) {
    Data data;
    own = GetCurrentProcessId();
    CHECK(own && !WSAStartup(0x202, &data), 1);
    const W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        n++;
    if (n > 2 && cmd[n - 2] == ' ' && (cmd[n - 1] == 'L' || cmd[n - 1] == 'H'))
        together(cmd[n - 1] == 'H');
    else
        single();
    CHECK(!WSACleanup(), 2);
    ExitProcess(0);
}
