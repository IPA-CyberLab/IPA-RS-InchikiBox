// Query only the virtual SCM. Both the four prerequisites and the one
// dependent job are our own images in the session being tested.
#include "../services/winsvc.h"
typedef unsigned char B;
typedef struct {
    void *key, *label;
    Status status;
    D pad;
} Row;
_Static_assert(sizeof(Row) == 48 && __builtin_offsetof(Row, status) == 16, "ENUM_SERVICE_STATUS");
API int EnumDependentServicesA(H, D, Row *, D, D *, D *);
API int EnumDependentServicesW(H, D, Row *, D, D *, D *);
API W *GetCommandLineW(void);
static union {
    Row row;
    B bytes[256];
} out;
static const W *const roots[] = {L"dnscache", L"iphlpsvc", L"NetProfM", L"WinHttpAutoProxySvc"};
#ifdef JAPANESE_DEPENDENT
static const W label[] = L"日本 Offline";
static const char cp932[] = "\x93\xfa\x96\x7b Offline";
#else
static const W label[] = L"InchikiBox Boot Job";
#endif
static H manager;
enum { Sentinel = 0x45321234 };
static int equal(const W *left, const W *right) {
    while (*left && *left == *right) {
        left++;
        right++;
    }
    return *left == *right;
}
static void string_at(D pos, const W *s, int wide) {
    do {
        CHECK(out.bytes[pos++] == *s, 1);
        if (wide)
            CHECK(!out.bytes[pos++], 2);
    } while (*s++);
}
static int read_list(H root, int wide, D mask, D size, D *need, D *n) {
    Row *buf = size ? &out.row : 0;
    return wide ? EnumDependentServicesW(root, mask, buf, size, need, n)
                : EnumDependentServicesA(root, mask, buf, size, need, n);
}
static void check_result(H root, int wide, D filter, D state) {
    D n = Sentinel, need = Sentinel;
    D key = sizeof NAME / (wide ? 1 : 2);
#ifdef JAPANESE_DEPENDENT
    D size = sizeof(Row) + key + (wide ? sizeof label : sizeof cp932);
#else
    D size = sizeof(Row) + key + sizeof label / (wide ? 1 : 2);
#endif
    int ok = read_list(root, wide, filter, 0, &need, &n);
    if (!state) {
        CHECK(ok && !n && need == Sentinel, 3);
        return;
    }
    CHECK(!ok && GetLastError() == 234 && n == 0 && need == size, 4);
    for (D i = 0; i < sizeof(out); i++)
        out.bytes[i] = 0x6d;
    n = need = Sentinel;
    CHECK(!read_list(root, wide, filter, size - 1, &need, &n) && GetLastError() == 234 && n == 0 &&
              need == size,
          5);
    for (D i = 0; i < sizeof(out); i++)
        CHECK(out.bytes[i] == 0x6d, 6);
    n = need = Sentinel;
    CHECK(read_list(root, wide, filter, size, &need, &n) && n == 1 && need == Sentinel &&
              out.bytes[size] == 0x6d,
          7);
    CHECK(out.row.key == out.bytes + sizeof(Row) && out.row.label == out.bytes + sizeof(Row) + key,
          8);
    CHECK(out.row.status.type == 16 && out.row.status.state == state &&
              out.row.status.accepted == (state == 4) && !out.row.pad,
          9);
    string_at(sizeof(Row), NAME, wide);
#ifdef JAPANESE_DEPENDENT
    const B *expected = wide ? (const B *)label : (const B *)cp932;
    for (D i = 0; i < size - sizeof(Row) - key; i++)
        CHECK(out.bytes[sizeof(Row) + key + i] == expected[i], 23);
#else
    string_at(sizeof(Row) + key, label, wide);
#endif
}
static void query(const W *key, D state) {
    H root = OpenServiceW(manager, key, 8);
    CHECK(root, 10);
    Status status;
    CHECK(!QueryServiceStatus(root, &status) && GetLastError() == 5, 11);
    D need = Sentinel, n = Sentinel;
    CHECK(!EnumDependentServicesA(root, 0, 0, 0, &need, &n) && GetLastError() == 87, 12);
    CHECK(!EnumDependentServicesW(root, 4, 0, 0, &need, &n) && GetLastError() == 87, 13);
    CHECK(n == Sentinel && need == Sentinel, 14);
    for (D i = 0; i < 2; i++) {
        check_result(root, i, 3, state);
        check_result(root, i, 2, state == 1 ? 1 : 0);
        check_result(root, i, 1, state == 4 ? 4 : 0);
    }
    CHECK(CloseServiceHandle(root), 15);
    CHECK(!EnumDependentServicesW(root, 3, 0, 0, &need, &n) && GetLastError() == 6, 16);
}
void start(void) {
    const W *p = GetCommandLineW();
    while (*p && *p != ' ')
        p++;
    CHECK(*p, 17);
    D state = equal(p + 1, L"running") ? 4 : equal(p + 1, L"stored") ? 1 : 0;
    manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 18);
    D need = Sentinel, n = Sentinel;
    CHECK(!EnumDependentServicesW(manager, 3, 0, 0, &need, &n) && GetLastError() == 6, 19);
    H weak = OpenServiceW(manager, roots[0], 4);
    CHECK(weak && !EnumDependentServicesA(weak, 3, 0, 0, &need, &n) && GetLastError() == 5 &&
              CloseServiceHandle(weak),
          20);
    CHECK(n == Sentinel && need == Sentinel, 21);
    for (D i = 0; i < 4; i++)
        query(roots[i], state);
    if (state)
        query(NAME, 0);
    if (state != 4)
        query(L"msiserver", 0);
    CHECK(CloseServiceHandle(manager), 22);
    mark(state == 4 ? 'Y' : state ? 'S' : 'E');
    ExitProcess(0);
}
