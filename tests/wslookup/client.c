#include "../wsa/api.h"
typedef struct {
    W family, port;
    D flow;
    B addr[16];
    D scope;
} Addr6;
typedef struct Info {
    int flags, family, kind, protocol;
    S size;
    void *canonical, *address;
    struct Info *next;
} Info;
_Static_assert(sizeof(Info) == 48 && __builtin_offsetof(Info, address) == 32, "ADDRINFO");
_Static_assert(sizeof(Addr6) == 28 && __builtin_offsetof(Addr6, scope) == 24, "SOCKADDR_IN6");
API int getaddrinfo(const char *, const char *, const Info *, Info **);
API int GetAddrInfoW(const W *, const W *, const Info *, Info **);
API void freeaddrinfo(Info *);
API void FreeAddrInfoW(Info *);
API int getnameinfo(const void *, int, char *, D, char *, D, int);
API int GetNameInfoW(const void *, int, W *, D, W *, D, int);
API int GetComputerNameW(W *, D *);
static char name[64], port[8];
static W wide[64], service[8];
static int match(const W *w, const char *s) {
    for (D i = 0; i < 64; ++i) {
        if (w[i] != (B)s[i])
            return 0;
        if (!w[i])
            return 1;
    }
    return 0;
}
static void local6(const Info *r, W number, B last, int code) {
    CHECK(r && r->address && r->family == 23 && r->size == 28, code);
    const Addr6 *a = r->address;
    CHECK(a->family == 23 && a->port == htons(number) && !a->flow && !a->scope, code + 1);
    for (unsigned i = 0; i < 15; i++)
        CHECK(!a->addr[i], code + 2);
    CHECK(a->addr[15] == last, code + 3);
}
static void local_only(void) {
    Info hint = {2, 0, 2, 17}, *r;
    CHECK(!getaddrinfo("LOCALHOST.", "41641", &hint, &r), 30);
    local6(r, 41641, 1, 31);
    CHECK(r->canonical && match(L"localhost", r->canonical) && r->kind == 2 && r->protocol == 17,
          35);
    CHECK(r->next && !r->next->canonical && !r->next->next && r->next->family == 2 &&
              r->next->size == 16,
          36);
    Addr *a = r->next->address;
    CHECK(a->ip == 0x0100007f && a->port == htons(41641), 37);
    CHECK(!getnameinfo(r->address, 28, name, 64, port, 8, 4) && match(L"localhost", name), 38);
    CHECK(!getnameinfo(a, 16, name, 64, port, 8, 4) && match(L"localhost", name), 39);
    r->next->next = r;
    r->canonical = (void *)1;
    freeaddrinfo(r);

    hint.family = 23;
    D n = 64;
    W station[64];
    CHECK(GetComputerNameW(station, &n), 40);
    CHECK(!GetAddrInfoW(station, L"23", &hint, &r) && !r->next, 41);
    local6(r, 23, 1, 42);
    FreeAddrInfoW(r);
    hint.flags = 1;
    CHECK(!getaddrinfo(0, "0", &hint, &r), 46);
    local6(r, 0, 0, 47);
    freeaddrinfo(r);

    hint.flags = 12;
    CHECK(!GetAddrInfoW(L"fe80::1234%42", L"65535", &hint, &r), 51);
    Addr6 *b = r->address;
    CHECK(b->scope == 42 && b->addr[0] == 0xfe && b->addr[1] == 0x80 && b->addr[15] == 0x34, 52);
    CHECK(!getnameinfo(b, 28, name, 64, port, 8, 10) && match(L"fe80::1234%42", name) &&
              match(L"65535", port),
          53);
    name[0] = port[0] = '?';
    CHECK(getnameinfo(b, 28, name, 64, port, 2, 10) == 10014 && name[0] == '?' && port[0] == '?',
          54);
    CHECK(getnameinfo(b, 27, name, 64, port, 8, 10) == 10014, 55);
    CHECK(getnameinfo(b, 28, name, 64, port, 8, 4) == 11001, 56);
    FreeAddrInfoW(r);
    const char *bad[] = {"fe80::%",   "fe80::%name", "::1%1%2",         "::1%268435456",
                         "127.0.0.1", "localhost",   "2001:db8:1::2::3"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        r = (void *)1;
        CHECK(getaddrinfo(bad[i], "123", &hint, &r) == 11001 && !r && WSAGetLastError() == 11001,
              57);
    }
    CHECK(getaddrinfo("::1", "http", &hint, &r) == 11001 && !r, 58);
    CHECK(!getaddrinfo("2001:db8::ffff", "123", &hint, &r), 59);
    CHECK(!getnameinfo(r->address, 28, name, 64, port, 8, 10) && match(L"2001:db8::ffff", name),
          60);
    S fd = socket(23, 2, 17);
    CHECK(fd != BAD && connect(fd, r->address, 28) == -1 && WSAGetLastError() == 10013, 61);
    CHECK(!closesocket(fd), 62);
    freeaddrinfo(r);
}
void start(void) {
    Data d;
    CHECK(!WSAStartup(0x202, &d), 1);
    // Numeric addresses only on the reference machine. No DNS or socket.
    Info hint = {4, 23, 1, 6}, *r;
    CHECK(!GetAddrInfoW(L"::1", L"41641", &hint, &r), 2);
    local6(r, 41641, 1, 3);
    CHECK(r->kind == 1 && r->protocol == 6, 7);
    CHECK(!getnameinfo(r->address, 28, name, 64, port, 8, 10), 8);
    CHECK(match(L"::1", name) && match(L"41641", port), 9);
    FreeAddrInfoW(r);
    hint.family = 0;
    CHECK(!getaddrinfo("0:0:0:0:0:0:0:1", "65535", &hint, &r), 10);
    local6(r, 65535, 1, 11);
    CHECK(!GetNameInfoW(r->address, 28, wide, 64, service, 8, 10), 15);
    CHECK(match(wide, "::1") && match(service, "65535"), 16);
    freeaddrinfo(r);
    const W *cmd = GetCommandLineW();
    D i = 0;
    while (cmd[i])
        ++i;
    if (i >= 8 && match(cmd + i - 8, " private"))
        local_only();
    CHECK(!WSACleanup(), 17);
    ExitProcess(0);
}
