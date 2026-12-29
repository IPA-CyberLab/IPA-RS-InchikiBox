#include "../wsa/api.h"
API int listen(S, int);
API S accept(S, Addr *, int *);
API int shutdown(S, int);
typedef struct {
    W family, port;
    D flow;
    B ip[16];
    D scope;
} Addr6;
_Static_assert(sizeof(Addr6) == 28 && __builtin_offsetof(Addr6, ip) == 8 &&
                   __builtin_offsetof(Addr6, scope) == 24,
               "Windows SOCKADDR_IN6");
static Addr6 here(W port) {
    Addr6 a = {23};
    a.port = htons(port);
    a.ip[15] = 1;
    return a;
}
static int matches6(const Addr6 *a, W port) {
    for (int i = 0; i < 15; ++i)
        if (a->ip[i])
            return 0;
    return a->family == 23 && a->port == port && !a->flow && !a->scope && a->ip[15] == 1;
}
static S server(Addr6 *a, int kind) {
    S s = socket(23, kind, 0);
    CHECK(s != BAD && !bind(s, (const Addr *)a, 28), 10);
    int n = 28;
    CHECK(!getsockname(s, (Addr *)a, &n) && n == 28 && a->port && matches6(a, a->port), 11);
    if (kind == 1)
        CHECK(!listen(s, 3), 12);
    return s;
}
static S connect6(const Addr6 *a, int kind) {
    S s = socket(23, kind, kind == 1 ? 6 : 17);
    CHECK(s != BAD && !connect(s, (const Addr *)a, 28), 13);
    Addr6 target;
    int n = 28;
    CHECK(!getpeername(s, (Addr *)&target, &n) && n == 28 && matches6(&target, a->port), 14);
    return s;
}
static void single(void) {
    for (int kind = 1; kind <= 2; ++kind) {
        Addr6 a = here(0), from;
        S host = server(&a, kind), client = connect6(&a, kind);
        struct {
            Addr6 a;
            D sentinel;
        } source;
        source.sentinel = 0x12345678;
        int n = sizeof(source);
        CHECK(!getsockname(client, (Addr *)&source.a, &n) && n == 28 &&
                  source.sentinel == 0x12345678,
              15);
        CHECK(source.a.port && matches6(&source.a, source.a.port), 16);
        CHECK(send(client, "Z", 1, 0) == 1, 17);
        char byte;
        if (kind == 1) {
            S child = accept(host, (Addr *)&from, &n);
            CHECK(child != BAD && n == 28 && matches6(&from, source.a.port), 18);
            CHECK(!closesocket(host) && !shutdown(client, 1), 19);
            CHECK(recv(child, &byte, 1, 0) == 1 && byte == 'Z' && !recv(child, &byte, 1, 0), 20);
            CHECK(send(child, "T", 1, 0) == 1 && !shutdown(child, 1), 21);
            CHECK(recv(client, &byte, 1, 0) == 1 && byte == 'T' && !recv(client, &byte, 1, 0), 22);
            CHECK(!closesocket(child), 23);
        } else {
            CHECK(recvfrom(host, &byte, 1, 0, (Addr *)&from, &n) == 1 && byte == 'Z', 24);
            CHECK(n == 28 && matches6(&from, source.a.port), 25);
            CHECK(sendto(host, "U", 1, 0, (const Addr *)&from, n) == 1, 26);
            CHECK(recv(client, &byte, 1, 0) == 1 && byte == 'U' && !closesocket(host), 27);
        }
        CHECK(!closesocket(client), 28);
    }
}
// Policy and queue invariants only. Never run this branch on a reference OS.
static void private_checks(void) {
    Addr6 a = here(42861), out = here(0);
    S v6 = socket(23, 2, 17), client = socket(23, 2, 0);
    CHECK(v6 != BAD && client != BAD, 30);
    Addr ip4 = local(42861);
    CHECK(bind(v6, &ip4, 16) == -1 && WSAGetLastError() == 10047, 31);
    CHECK(bind(v6, (Addr *)&a, 27) == -1 && WSAGetLastError() == 10014, 32);
    a.flow = 1;
    CHECK(bind(v6, (Addr *)&a, 28) == -1 && WSAGetLastError() == 10045, 33);
    a.flow = 0;
    a.scope = 1;
    CHECK(connect(v6, (Addr *)&a, 28) == -1 && WSAGetLastError() == 10013, 34);
    a.scope = 0;
    for (int i = 0; i < 16; ++i) {
        a.ip[i] = 2;
        CHECK(sendto(v6, "x", 1, 0, (Addr *)&a, 28) == -1 && WSAGetLastError() == 10013, 35);
        a.ip[i] = 0;
    }
    a.ip[10] = a.ip[11] = 255;
    a.ip[12] = 127;
    a.ip[15] = 1;
    CHECK(connect(v6, (Addr *)&a, 28) == -1 && WSAGetLastError() == 10013, 36);
    a = here(42861);
    a.ip[15] = 0;
    CHECK(!bind(v6, (Addr *)&a, 28), 37);
    int n = 28;
    CHECK(!getsockname(v6, (Addr *)&out, &n) && n == 28 && out.family == 23 && !out.ip[15], 38);
    a.ip[15] = 1;
    S v4 = socket(2, 2, 17);
    CHECK(v4 != BAD && !bind(v4, &ip4, 16), 39);
    CHECK(connect(v4, (Addr *)&a, 28) == -1 && WSAGetLastError() == 10047, 40);
    CHECK(sendto(client, "6", 1, 0, (Addr *)&a, 28) == 1, 41);
    char byte = '!';
    n = 27;
    CHECK(recvfrom(v6, &byte, 1, 0, (Addr *)&out, &n) == -1 && WSAGetLastError() == 10014 &&
              n == 27 && byte == '!' && !out.ip[15],
          42);
    n = 28;
    CHECK(recvfrom(v6, &byte, 1, 0, (Addr *)&out, &n) == 1 && byte == '6' &&
              matches6(&out, out.port),
          43);
    D mode = 1;
    CHECK(!ioctlsocket(v4, 0x8004667e, &mode), 44);
    CHECK(recv(v4, &byte, 1, 0) == -1 && WSAGetLastError() == 10035, 45);
    CHECK(!closesocket(v4) && !closesocket(client) && !closesocket(v6), 46);
}
// Each pair shares two ports (one per transport) and one named event
// with the same names as every concurrent session. Byte values differ.
static void together(int listener, W tag) {
    Addr6 a = here(42861), from;
    H ready = CreateEventW(0, 1, 0, L"LocalV6Ready");
    CHECK(ready, 50);
    char token = (char)tag, reply = (char)(tag + 1), byte;
    S udp, tcp;
    if (listener) {
        udp = server(&a, 2);
        tcp = server(&a, 1);
        CHECK(SetEvent(ready), 51);
        int n = 28;
        CHECK(recvfrom(udp, &byte, 1, 0, (Addr *)&from, &n) == 1 && byte == token, 52);
        CHECK(n == 28 && matches6(&from, from.port) && from.port != a.port, 53);
        CHECK(sendto(udp, &reply, 1, 0, (Addr *)&from, 28) == 1, 54);
        n = 27;
        CHECK(accept(tcp, (Addr *)&from, &n) == BAD && WSAGetLastError() == 10014, 55);
        n = 28;
        S child = accept(tcp, (Addr *)&from, &n);
        CHECK(child != BAD && n == 28 && matches6(&from, from.port), 56);
        CHECK(recv(child, &byte, 1, 0) == 1 && byte == reply && !recv(child, &byte, 1, 0), 57);
        CHECK(send(child, &token, 1, 0) == 1 && !closesocket(child), 58);
    } else {
        CHECK(!WaitForSingleObject(ready, 4000), 59);
        udp = connect6(&a, 2);
        CHECK(send(udp, &token, 1, 0) == 1 && recv(udp, &byte, 1, 0) == 1 && byte == reply, 60);
        tcp = connect6(&a, 1);
        CHECK(send(tcp, &reply, 1, 0) == 1 && !shutdown(tcp, 1), 61);
        CHECK(recv(tcp, &byte, 1, 0) == 1 && byte == token && !recv(tcp, &byte, 1, 0), 62);
    }
    CHECK(!closesocket(udp) && !closesocket(tcp) && CloseHandle(ready), 63);
}
void start(void) {
    Data d;
    CHECK(!WSAStartup(0x202, &d), 1);
    const W *cmd = GetCommandLineW();
    unsigned i = 0;
    while (cmd[i])
        ++i;
    if (i >= 3 && cmd[i - 3] == ' ' && (cmd[i - 2] == 'S' || cmd[i - 2] == 'C'))
        together(cmd[i - 2] == 'S', cmd[i - 1]);
    else if (i >= 2 && cmd[i - 2] == ' ' && cmd[i - 1] == 'P')
        private_checks();
    else
        single();
    CHECK(!WSACleanup(), 2);
    ExitProcess(0);
}
