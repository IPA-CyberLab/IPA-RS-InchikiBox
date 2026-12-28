#include "../wsa/api.h"
typedef struct Info {
    int flags, family, kind, protocol;
    S size;
    void *canonical;
    Addr *address;
    struct Info *next;
} Info;
_Static_assert(sizeof(Info) == 48 && __builtin_offsetof(Info, address) == 32, "ADDRINFO");
API int GetComputerNameW(W *, D *);
API int gethostname(char *, int);
API int GetHostNameW(W *, int);
API int getaddrinfo(const char *, const char *, const Info *, Info **);
API int GetAddrInfoW(const W *, const W *, const Info *, Info **);
API void freeaddrinfo(Info *);
API void FreeAddrInfoW(Info *);
API int getnameinfo(const Addr *, int, char *, D, char *, D, int);
API int GetNameInfoW(const Addr *, int, W *, D, W *, D, int);
API int inet_pton(int, const char *, void *);
API int InetPtonW(int, const W *, void *);
API const char *inet_ntop(int, const void *, char *, S);
API const W *InetNtopW(int, const void *, W *, S);
static W label[256], host[256], port[16];
static char text[256], service[16];
static int match(const W *wide, const char *bytes) {
    for (D i = 0; i < 256; i++) {
        if (wide[i] != (B)bytes[i])
            return 0;
        if (!bytes[i])
            return 1;
    }
    return 0;
}
static void numeric(void) {
    D ip = 0x8899;
    CHECK(!inet_pton(2, "300.2.3.4", &ip), 10);
    CHECK(!InetPtonW(2, L"127.0.0.1.", &ip), 11);
    CHECK(inet_pton(2, "192.0.2.1", &ip) == 1 && ip == 0x010200c0, 12);
    CHECK(InetNtopW(2, &ip, host, 256) == host && match(host, "192.0.2.1"), 13);
    CHECK(InetPtonW(2, L"255.243.202.196", &ip) == 1 && ip == 0xc4caf3ff, 14);
    CHECK(inet_ntop(2, &ip, text, 16) == text && match(L"255.243.202.196", text), 15);
    CHECK(!inet_ntop(2, &ip, text, 15), 16);
}
static void local_only(void) {
    // Only entered by the Linux test driver with the explicit "private" marker.
    // Never print or look up a real computer name on a Windows runner.
    D n = 256;
    CHECK(GetComputerNameW(label, &n) && n == 15 && label[0] == 'I' && label[1] == 'B', 40);
    CHECK(!gethostname(text, 256) && match(label, text), 41);
    CHECK(!GetHostNameW(host, 256) && match(host, text), 42);
    CHECK(GetHostNameW(host, 15) == -1 && WSAGetLastError() == 10014, 43);
    Info hint = {2, 2, 2, 17}, *result;
    CHECK(!GetAddrInfoW(label, L"41641", &hint, &result) && result && !result->next, 44);
    CHECK(result->canonical && match(result->canonical, text), 45);
    CHECK(result->address->ip == 0x0100007f && result->address->port == htons(41641), 46);
    FreeAddrInfoW(result);
    CHECK(getaddrinfo("absent.invalid", "9", &hint, &result) == 11001 && !result, 47);
    CHECK(WSAGetLastError() == 11001, 48);
    hint.flags = 4;
    CHECK(getaddrinfo("localhost", "9", &hint, &result) == 11001 && !result, 49);
    hint.flags = 1;
    CHECK(!getaddrinfo(0, "0", &hint, &result) && result && !result->address->ip, 50);
    freeaddrinfo(result);
    for (unsigned i = 0; i < 550; i++) {
        CHECK(!getaddrinfo("LOCALHOST.", "9", &hint, &result) && result && !result->next, 51);
        freeaddrinfo(result);
    }
}
void start(void) {
    Data d;
    CHECK(!WSAStartup(0x202, &d), 1);
    numeric();
    Info hint = {4, 2, 1, 6}, *result = 0;
    CHECK(!GetAddrInfoW(L"127.0.0.1", L"65535", &hint, &result) && result, 20);
    CHECK(result->size == 16 && result->family == 2 && result->protocol == 6 && result->kind == 1, 21);
    CHECK(result->address->ip == 0x0100007f && result->address->port == 65535, 22);
    CHECK(!getnameinfo(result->address, 16, text, 256, service, 16, 10), 23);
    CHECK(match(L"127.0.0.1", text) && match(L"65535", service), 24);
    FreeAddrInfoW(result);
    hint.flags = 0;
    CHECK(!getaddrinfo("localhost", "123", &hint, &result) && result, 25);
    CHECK(!GetNameInfoW(result->address, 16, host, 256, port, 16, 10), 26);
    CHECK(match(host, "127.0.0.1") && match(port, "123"), 27);
    freeaddrinfo(result);
    const W *cmd = GetCommandLineW();
    unsigned i = 0;
    while (cmd[i])
        i++;
    if (i >= 8 && match(cmd + i - 8, " private"))
        local_only();
    CHECK(!WSACleanup(), 2);
    ExitProcess(0);
}
