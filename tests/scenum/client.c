// Only for InchikiBox and our own session fixtures. No reference host SCM.
#include "../services/winsvc.h"
typedef unsigned char B;
typedef struct {
    const void *key, *display;
    Status value;
} Basic;
typedef struct {
    const void *key, *display;
    Process value;
} Extended;
_Static_assert(sizeof(Basic) == 48 && sizeof(Extended) == 56 &&
                   __builtin_offsetof(Extended, value) == 16,
               "Win64 service status enumeration ABI");
API W *GetCommandLineW(void);
API int EnumServicesStatusW(H, D, D, void *, D, D *, D *, D *);
API int EnumServicesStatusA(H, D, D, void *, D, D *, D *, D *);
API int EnumServicesStatusExW(H, D, D, D, void *, D, D *, D *, D *, const W *);
API int EnumServicesStatusExA(H, D, D, D, void *, D, D *, D *, D *, const char *);
static const W *keys[] = {
    NAME, L"Dnscache", L"iphlpsvc", L"netprofm", L"WinHttpAutoProxySvc", L"msiserver"};
static const char *names[] = {"IBoxTest-F64A19D5",   "Dnscache", "iphlpsvc", "netprofm",
                              "WinHttpAutoProxySvc", "msiserver"};
static const W title[] = L"日本語 Demo";
static const char label[] = "\x93\xfa\x96\x7b\x8c\xea Demo";
static B buffer[2056] __attribute__((aligned(8)));
static D length(const void *name, int wide) {
    const B *p = name;
    D n = 0;
    while (p[n] || (wide && p[n + 1]))
        n += 1 + wide;
    return n + 1 + wide;
}
static int equal(const void *a, const void *b, D n) {
    for (D i = 0; i < n; ++i)
        if (((const B *)a)[i] != ((const B *)b)[i])
            return 0;
    return 1;
}
static int mode(const W *verb) {
    const W *p = GetCommandLineW();
    while (*p && *p != ' ')
        p++;
    return *p && length(p + 1, 1) == length(verb, 1) && equal(p + 1, verb, length(verb, 1));
}
static int list(D which, H m, D type, D state, void *base, D cap, D *need, D *n, D *next) {
    switch (which) {
    case 0:
        return EnumServicesStatusA(m, type, state, base, cap, need, n, next);
    case 1:
        return EnumServicesStatusW(m, type, state, base, cap, need, n, next);
    case 2:
        return EnumServicesStatusExA(m, 0, type, state, base, cap, need, n, next, "");
    default:
        return EnumServicesStatusExW(m, 0, type, state, base, cap, need, n, next, 0);
    }
}
static const void *field(unsigned index, int wide, int display) {
    if (!index && display)
        return wide ? (const void *)title : (const void *)label;
    return wide ? (const void *)keys[index] : (const void *)names[index];
}
static void compare_status(H manager, const B *row, unsigned index, unsigned which) {
    int wide = which & 1;
    const Basic *record = (const Basic *)row;
    for (int j = 0; j < 2; ++j) {
        const void *expect = field(index, wide, j);
        D bytes = length(expect, wide);
        const B *p = j ? record->display : record->key;
        CHECK(p >= buffer && p <= buffer + 2048 - bytes && equal(p, expect, bytes), 11 + j);
    }
    H f = OpenServiceW(manager, keys[index], 4);
    D n;
    Process p;
    CHECK(f && QueryServiceStatusEx(f, 0, &p, sizeof p, &n), 13);
    CHECK(equal(row + 16, &p, which >= 2 ? sizeof p : sizeof p.status), 14);
    CHECK(p.status.state == (index ? 4 : 1) && p.status.type == (index ? 32 : 16), 15);
    CHECK(p.pid == (index ? 8 : 0) && !p.flags && CloseServiceHandle(f), 16);
}
static void check(H m, unsigned which, unsigned first, unsigned end) {
    D sizes[6], total = 0, n = 77, need = 99, next = 0;
    int wide = which & 1;
    D stride = which >= 2 ? sizeof(Extended) : sizeof(Basic);
    for (D i = first; i < end; ++i) {
        sizes[i] = stride + length(field(i, wide, 0), wide) + length(field(i, wide, 1), wide);
        total += sizes[i];
    }
    CHECK(total <= 2048, 17);
    int ok = list(which, m, 0x3b, 3, 0, 0, &need, &n, &next);
    CHECK(!n && need == total && (total ? !ok && GetLastError() == 234 : ok && !next), 18);
    if (!total)
        return;
    next = 0;
    buffer[total] = 0xad;
    CHECK(list(which, m, 0x30, 3, buffer, total, &need, &n, &next) && n == end - first && !next &&
              !need && buffer[total] == 0xad,
          19);
    for (D i = first; i < end; i++)
        compare_status(m, buffer + stride * (i - first), i, which);
    buffer[0] = 0xcd;
    CHECK(!list(which, m, 0x30, 3, buffer, sizes[first] - 1, &need, &n, &next) &&
              GetLastError() == 234 && !n && need == total && buffer[0] == 0xcd,
          20);
    for (D i = first; i < end; ++i) {
        D old = next;
        buffer[sizes[i]] = 0xab;
        total -= sizes[i];
        ok = list(which, m, 0x30, 3, buffer, sizes[i], &need, &n, &next);
        CHECK(n == 1 && need == total && buffer[sizes[i]] == 0xab, 21);
        CHECK(total ? !ok && GetLastError() == 234 && next != old && next : ok && !next, 22);
        compare_status(m, buffer, i, which);
    }
    CHECK(list(which, m, 0x30, 2, buffer, 2048, &need, &n, 0) && n == !first, 23);
    CHECK(list(which, m, 0x30, 1, buffer, 2048, &need, &n, 0) && n == end - 1, 24);
    CHECK(list(which, m, 0x10, 3, buffer, 2048, &need, &n, 0) && n == !first, 25);
    CHECK(list(which, m, 0x20, 3, buffer, 2048, &need, &n, 0) && n == end - 1, 26);
}
void start(void) {
    D n, need;
    H weak = OpenSCManagerW(0, 0, 1);
    CHECK(weak && !EnumServicesStatusW(weak, 0x30, 3, 0, 0, &need, &n, 0) && GetLastError() == 5 &&
              CloseServiceHandle(weak),
          2);
    H m = OpenSCManagerW(0, 0, 4);
    CHECK(m, 3);
    CHECK(!EnumServicesStatusExA(m, 1, 0x30, 3, 0, 0, &need, &n, 0, 0) && GetLastError() == 124, 4);
    CHECK(!EnumServicesStatusW(m, 0x30, 0, 0, 0, &need, &n, 0) && GetLastError() == 87, 5);
    CHECK(!EnumServicesStatusW(m, 0, 3, 0, 0, &need, &n, 0) && GetLastError() == 87, 6);
    CHECK(EnumServicesStatusExW(m, 0, 0x30, 3, 0, 0, &need, &n, 0, L"other") && !need && !n, 7);
    CHECK(EnumServicesStatusA(m, 0xb, 3, 0, 0, &need, &n, 0) && !n && !need, 8);
    CHECK(mode(L"empty") || mode(L"mixed") || mode(L"stored") || mode(L"running"), 9);
    unsigned first = mode(L"stored") || mode(L"mixed") ? 0 : 1;
    unsigned end = mode(L"running") || mode(L"mixed") ? 6 : 1;
    for (D i = 0; i < 4; ++i)
        check(m, i, first, end);
    CHECK(CloseServiceHandle(m), 27);
    CHECK(!EnumServicesStatusA(m, 0x30, 3, 0, 0, &need, &n, 0) && GetLastError() == 6, 28);
    mark('E');
    ExitProcess(0);
}
