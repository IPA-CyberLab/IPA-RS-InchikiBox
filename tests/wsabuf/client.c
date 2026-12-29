#include "../wsa/api.h"
typedef struct {
    D len, padding;
    char *ptr;
} Span;
_Static_assert(sizeof(Span) == 16 && __builtin_offsetof(Span, ptr) == 8, "WSABUF");
API S WSASocketW(int, int, int, const void *, D, D);
API S WSASocketA(int, int, int, const void *, D, D);
API int WSASend(S, Span *, D, D *, D, H, H);
API int WSASendTo(S, Span *, D, D *, D, const Addr *, int, H, H);
API int WSARecv(S, Span *, D, D *, D *, H, H);
API int WSARecvFrom(S, Span *, D, D *, D *, Addr *, int *, H, H);
API int listen(S, int);
API int shutdown(S, int);
API S accept(S, Addr *, int *);
API int setsockopt(S, int, int, const void *, int);
typedef struct {
    Addr a;
    D tail[3];
} IP;
static IP here(int family) {
    IP ip = {0};
    if (family == 2)
        ip.a = local(0);
    else {
        ip.a.family = 23;
        ip.tail[1] = htonl(1);
    }
    return ip;
}
static void single(int family, int kind) {
    int size = family == 2 ? 16 : 28, length = size;
    S host = WSASocketW(family, kind, 0, 0, 0, 128);
    S client = WSASocketA(family, kind, kind == 1 ? 6 : 17, 0, 0, 0);
    CHECK(host != BAD && client != BAD, 11);
    IP dst = here(family), src;
    CHECK(!bind(host, &dst.a, size) && !getsockname(host, &dst.a, &length), 12);
    CHECK(length == size && dst.a.port && dst.a.family == family, 13);
    S peer = host;
    D n = 9123, flags = 0;
    Span packet[] = {{2, 0xfefefefe, "AB"}, {1, 0, "C"}, {3, 0, "DEF"}};
    if (kind == 1) {
        CHECK(!listen(host, 1) && !connect(client, &dst.a, size), 14);
        peer = accept(host, 0, 0);
        CHECK(peer != BAD, 15);
        CHECK(!WSASend(client, packet, 3, &n, 0, 0, 0) && n == 6, 16);
        CHECK(!shutdown(client, 1), 17);
    } else {
        CHECK(!WSASendTo(client, packet, 3, &n, 0, &dst.a, size, 0, 0) && n == 6, 18);
    }
    char a[4] = "###", b[8] = "#######";
    Span buffers[] = {{1, 0xfeedface, a + 1}, {2, 0, b + 4}, {4, 0, b + 0}};
    if (kind == 1) {
        // Loopback may still return a short read. Accumulate bytes
        // without assuming that a complete send is one stream receive.
        D total = 0;
        while (total < 6) {
            CHECK(!WSARecv(peer, buffers, 3, &n, &flags, 0, 0), 19);
            CHECK(n && n <= 6 - total && flags == 0, 20);
            for (D j = 0; j < n; j++) {
                char c = j == 0 ? a[1] : j < 3 ? b[j + 3] : b[j - 3];
                CHECK(c == 'A' + total + j, 21);
            }
            total += n;
        }
        CHECK(!WSARecv(peer, buffers, 3, &n, &flags, 0, 0) && !n, 22);
        CHECK(!closesocket(peer), 23);
    } else {
        length = 28;
        CHECK(!WSARecvFrom(host, buffers, 3, &n, &flags, &src.a, &length, 0, 0), 24);
        CHECK(n == 6 && !flags && length == size && src.a.family == family && src.a.port, 25);
        CHECK(a[1] == 'A' && b[4] == 'B' && b[5] == 'C' && b[0] == 'D' && b[1] == 'E' &&
                  b[2] == 'F',
              26);
        CHECK(!WSASendTo(host, packet, 3, &n, 0, &src.a, size, 0, 0) && n == 6, 27);
        char reply[6];
        CHECK(recv(client, reply, 6, 0) == 6 && reply[5] == 'F', 28);
    }
    CHECK(a[0] == '#' && a[2] == '#' && b[3] == '#' && b[6] == '#', 29);
    CHECK(!closesocket(host) && !closesocket(client), 30);
}
static char large[4096];
static void private_checks(void) {
    S host = WSASocketW(2, 2, 17, 0, 0, 128), client = socket(2, 2, 0);
    Addr dst = local(41370), src;
    CHECK(!bind(host, &dst, 16) && !connect(client, &dst, 16), 40);
    D n = 847, flags = 0;
    Span data[] = {{2, 0, "AB"}, {0, 0, 0}, {3, 0, "CDE"}};
    char a[4] = "###", b[4] = "###";
    Span buf[] = {{2, 0, a}, {3, 0, b}};
    CHECK(WSASocketW(2, 2, 0, 0, 3, 0) == BAD && WSAGetLastError() == 10045, 41);
    CHECK(WSASocketA(2, 2, 0, 0, 0, 2) == BAD && WSAGetLastError() == 10045, 42);
    CHECK(WSASend(client, data, 17, &n, 0, 0, 0) == -1 && WSAGetLastError() == 10055, 43);
    CHECK(WSASend(client, data, 0, &n, 0, 0, 0) == -1 && WSAGetLastError() == 10022, 44);
    CHECK(WSASend(client, data, 3, &n, 0, 0, &a) == -1 && WSAGetLastError() == 10045, 45);
    CHECK(n == 847, 46);
    Span huge[] = {{4096, 0, large}, {0xffffffffu, 0, b}};
    CHECK(WSASend(client, huge, 2, &n, 0, 0, 0) == -1 && WSAGetLastError() == 10040, 47);
    CHECK(!WSASend(client, data, 3, &n, 0, 0, 0) && n == 5, 48);
    buf[1].ptr = 0;
    CHECK(WSARecv(host, buf, 2, &n, &flags, 0, 0) == -1 && WSAGetLastError() == 10014, 49);
    buf[1].ptr = b;
    int len = 15;
    CHECK(WSARecvFrom(host, buf, 2, &n, &flags, &src, &len, 0, 0) == -1 &&
              WSAGetLastError() == 10014,
          50);
    CHECK(a[0] == '#' && n == 5 && !flags, 51);
    flags = 2;
    CHECK(!WSARecv(host, buf, 2, &n, &flags, 0, 0) && n == 5 && !flags && b[2] == 'E', 52);
    a[0] = b[0] = b[1] = '#';
    buf[1].len = 1;
    len = 16;
    CHECK(WSARecvFrom(host, buf, 2, &n, &flags, &src, &len, 0, 0) == -1 &&
              WSAGetLastError() == 10040,
          53);
    CHECK(src.port && a[0] == 'A' && b[0] == 'C' && b[1] == '#', 54);
    D on = 1;
    CHECK(!ioctlsocket(host, 0x8004667e, &on), 55);
    CHECK(WSARecv(host, buf, 2, &n, &flags, 0, 0) == -1 && WSAGetLastError() == 10035, 56);
    CHECK(!WSASend(client, data + 1, 1, &n, 0, 0, 0) && !n, 57);
    CHECK(!WSARecv(host, buf, 2, &n, &flags, 0, 0) && !n, 58);
    CHECK(!closesocket(host) && !closesocket(client), 59);
    host = socket(2, 1, 6);
    client = socket(2, 1, 0);
    D capacity = 3;
    CHECK(!setsockopt(host, 0xffff, 0x1002, &capacity, 4), 60);
    CHECK(!bind(host, &dst, 16) && !listen(host, 1) && !connect(client, &dst, 16), 61);
    S peer = accept(host, 0, 0);
    CHECK(!WSASend(client, data, 3, &n, 0, 0, 0) && n == 3, 62);
    buf[1].len = 3;
    b[0] = '#';
    CHECK(!WSARecv(peer, buf, 2, &n, &flags, 0, 0) && n == 3 && b[0] == 'C' && b[1] == '#', 63);
    CHECK(!closesocket(peer) && !closesocket(host) && !closesocket(client), 64);
}
void start(void) {
    Data d;
    CHECK(!WSAStartup(0x202, &d), 1);
    for (int family = 2; family <= 23; family += 21)
        for (int kind = 1; kind <= 2; ++kind)
            single(family, kind);
    const W *cmd = GetCommandLineW();
    unsigned i = 0;
    while (cmd[i])
        ++i;
    if (i >= 2 && cmd[i - 2] == ' ' && cmd[i - 1] == 'P')
        private_checks();
    CHECK(!WSACleanup(), 2);
    ExitProcess(0);
}
