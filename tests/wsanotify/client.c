#include "../wsa/api.h"
typedef struct {
    D mask;
    int error[10];
} Notices;
_Static_assert(sizeof(Notices) == 44, "WSANETWORKEVENTS");
enum { Read = 1, Write = 2, Accept = 8, Connect = 16, Close = 32 };
API H WSACreateEvent(void);
API int WSACloseEvent(H);
API int WSASetEvent(H);
API int WSAResetEvent(H);
API D WSAWaitForMultipleEvents(D, const H *, int, D, int);
API int WSAEventSelect(S, H, long);
API int WSAEnumNetworkEvents(S, H, Notices *);
API int listen(S, int);
API S accept(S, Addr *, int *);
API int shutdown(S, int);
API int setsockopt(S, int, int, const void *, int);
static D wait(H h, D ms) {
    return WSAWaitForMultipleEvents(1, &h, 0, ms, 0);
}
static void manual(void) {
    H pair[2] = {WSACreateEvent(), WSACreateEvent()};
    CHECK(pair[0] && pair[1] && pair[0] != pair[1], 10);
    CHECK(WSAWaitForMultipleEvents(2, pair, 0, 0, 0) == 258, 11);
    CHECK(WSASetEvent(pair[1]), 12);
    CHECK(WSAWaitForMultipleEvents(2, pair, 0, 0, 1) == 1, 13);
    CHECK(WSAWaitForMultipleEvents(2, pair, 1, 0, 0) == 258 && WSASetEvent(pair[0]), 14);
    CHECK(!WSAWaitForMultipleEvents(2, pair, 1, 0, 0) && !wait(pair[1], 0), 15);
    CHECK(WSAResetEvent(pair[1]) && wait(pair[1], 0) == 258, 16);
    CHECK(WSACloseEvent(pair[0]) && WSACloseEvent(pair[1]), 17);
}
static void check_network(S fd, H ev, D mask, int code) {
    struct {
        Notices list;
        D guard;
    } data;
    data.guard = 0x7d963af0;
    CHECK(!wait(ev, 2000) && !WSAEnumNetworkEvents(fd, ev, &data.list), code);
    CHECK(data.guard == 0x7d963af0 && data.list.mask == mask, code + 1);
    for (int i = 0; i < 10; ++i)
        if (mask & (1u << i))
            CHECK(!data.list.error[i], code + 2);
}
static void single(int kind) {
    S host = socket(2, kind, 0), client = socket(2, kind, 0);
    Addr dst = local(0);
    int length = 16;
    CHECK(host != BAD && client != BAD && !bind(host, &dst, 16) &&
              !getsockname(host, &dst, &length),
          20);
    H gate = WSACreateEvent();
    CHECK(gate, 21);
    S peer = host;
    if (kind == 1) {
        CHECK(!listen(host, 1) && !WSAEventSelect(host, gate, Accept), 22);
        CHECK(!connect(client, &dst, 16), 23);
        check_network(host, gate, Accept, 24);
        peer = accept(host, 0, 0);
        CHECK(peer != BAD && !closesocket(host), 27);
    } else
        CHECK(!connect(client, &dst, 16), 28);
    CHECK(!WSAEventSelect(peer, gate, Read | Close), 29);
    CHECK(wait(gate, 0) == 258 && send(client, "X", 1, 0) == 1, 30);
    check_network(peer, gate, Read, 31);
    CHECK(wait(gate, 0) == 258, 34);
    char c;
    CHECK(recv(peer, &c, 1, 0) == 1 && c == 'X', 35);
    CHECK(recv(peer, &c, 1, 0) == -1 && WSAGetLastError() == 10035, 36);
    CHECK(send(client, "Y", 1, 0) == 1, 37);
    check_network(peer, gate, Read, 38);
    CHECK(recv(peer, &c, 1, 0) == 1 && c == 'Y', 41);
    if (kind == 1) {
        CHECK(!shutdown(client, 1), 42);
        check_network(peer, gate, Close, 43);
        CHECK(recv(peer, &c, 1, 0) == 0, 46);
    }
    D zero = 0;
    CHECK(!WSAEventSelect(peer, 0, 0) && !ioctlsocket(peer, 0x8004667e, &zero), 47);
    CHECK(!closesocket(client) && !closesocket(peer) && WSACloseEvent(gate), 48);
}
static void private_checks(void) {
    S host = socket(2, 1, 6), client = socket(2, 1, 6);
    Addr dst = local(42370);
    D size = 3, zero = 0;
    CHECK(!setsockopt(host, 0xffff, 0x1002, &size, 4), 50);
    CHECK(!bind(host, &dst, 16) && !listen(host, 1), 51);
    H gate = WSACreateEvent(), signal = WSACreateEvent(), invalid = WSACreateEvent();
    CHECK(gate && signal && invalid, 52);
    CHECK(!WSAEventSelect(host, gate, Accept | Read | Close), 53);
    CHECK(!WSAEventSelect(client, signal, Connect | Write | Close), 54);
    CHECK(!connect(client, &dst, 16), 55);
    check_network(client, signal, Connect | Write, 56);
    check_network(host, gate, Accept, 59);
    S peer = accept(host, 0, 0);
    CHECK(peer != BAD && !closesocket(host), 62);
    CHECK(ioctlsocket(peer, 0x8004667e, &zero) == -1 && WSAGetLastError() == 10022, 63);
    CHECK(send(client, "abc", 3, 0) == 3, 64);
    CHECK(send(client, "d", 1, 0) == -1 && WSAGetLastError() == 10035, 65);
    CHECK(wait(signal, 0) == 258, 66);
    Notices data;
    CHECK(WSAEnumNetworkEvents(peer, invalid, &data) == -1 && WSAGetLastError() == 10022, 67);
    CHECK(WSAEnumNetworkEvents(peer, gate, 0) == -1 && WSAGetLastError() == 10014, 68);
    CHECK(WSAEventSelect(peer, gate, 4) == -1 && WSAGetLastError() == 10045, 69);
    check_network(peer, gate, Read, 70);
    CHECK(!WSAEnumNetworkEvents(peer, gate, &data) && !data.mask, 73);
    char bytes[3];
    CHECK(recv(peer, bytes, 1, 0) == 1 && bytes[0] == 'a', 74);
    check_network(client, signal, Write, 75);
    check_network(peer, gate, Read, 78);
    CHECK(recv(peer, bytes, 2, 2) == 2 && bytes[0] == 'b', 81);
    CHECK(!WSAEnumNetworkEvents(peer, 0, &data) && data.mask == Read && !wait(gate, 0), 82);
    CHECK(!WSAEnumNetworkEvents(peer, gate, &data) && !data.mask && wait(gate, 0) == 258, 83);
    CHECK(!shutdown(client, 1) && wait(gate, 0) == 258, 84);
    CHECK(recv(peer, bytes, 2, 0) == 2 && bytes[1] == 'c', 85);
    check_network(peer, gate, Close, 86);
    CHECK(!closesocket(peer), 89);
    check_network(client, signal, Close, 90);
    CHECK(!closesocket(client) && WSACloseEvent(gate) && WSACloseEvent(signal) &&
              WSACloseEvent(invalid),
          93);
    CHECK(!WSASetEvent(invalid) && WSAGetLastError() == 6, 94);
    CHECK(!WSACloseEvent(invalid) && WSAGetLastError() == 6, 95);
    S refused = socket(2, 1, 6);
    gate = WSACreateEvent();
    CHECK(!WSAEventSelect(refused, gate, Connect), 96);
    CHECK(connect(refused, &dst, 16) == -1 && WSAGetLastError() == 10061, 97);
    CHECK(!wait(gate, 0) && !WSAEnumNetworkEvents(refused, gate, &data) && data.mask == Connect &&
              data.error[4] == 10061,
          98);
    CHECK(WSACloseEvent(gate) && !closesocket(refused), 99);
}
void start(void) {
    Data d;
    CHECK(!WSAStartup(0x202, &d), 1);
    manual();
    single(1);
    single(2);
    const W *cmd = GetCommandLineW();
    unsigned i = 0;
    while (cmd[i])
        ++i;
    if (i >= 2 && cmd[i - 2] == ' ' && cmd[i - 1] == 'P')
        private_checks();
    CHECK(!WSACleanup(), 2);
    ExitProcess(0);
}
