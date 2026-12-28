#include "../wsa/api.h"
API int listen(S, int);
API S accept(S, Addr *, int *);
API int shutdown(S, int);
static S start_server(Addr *a) {
    int size = 16;
    S s = socket(2, 1, 6);
    CHECK(s != BAD && !bind(s, a, size) && !listen(s, 3), 10);
    CHECK(!getsockname(s, a, &size) && a->port && a->family == 2 && size == 16, 11);
    return s;
}
static S dial(Addr *a) {
    S s = socket(2, 1, 0);
    CHECK(s != BAD && !connect(s, a, 16), 12);
    Addr dst;
    int len = 16;
    CHECK(!getpeername(s, &dst, &len) && dst.ip == a->ip && dst.port == a->port, 13);
    return s;
}
static void self_test(void) {
    Addr a = local(0);
    S server = start_server(&a);
    D mode = 1;
    CHECK(!ioctlsocket(server, 0x8004667e, &mode), 14);
    CHECK(accept(server, 0, 0) == BAD && WSAGetLastError() == 10035, 15);
    mode = 0;
    CHECK(!ioctlsocket(server, 0x8004667e, &mode), 16);
    S client = dial(&a);
    Addr peer, from;
    int len = 16;
    S accepted = accept(server, &peer, &len);
    CHECK(accepted != BAD && accepted != server && accepted != client, 17);
    CHECK(!getsockname(client, &from, &len) && peer.ip == from.ip && peer.port == from.port, 18);
    CHECK(!closesocket(server), 19);
    CHECK(send(client, "abcde", 5, 0) == 5 && !shutdown(client, 1), 20);
    char part[3];
    CHECK(recv(accepted, part, 2, 2) == 2 && part[0] == 'a' && part[1] == 'b', 21);
    int total = 0;
    for (;;) {
        int n = recv(accepted, part, 3, 0);
        CHECK(n >= 0 && n <= 3, 22);
        if (!n)
            break;
        for (int i = 0; i < n; i++)
            CHECK(part[i] == 'a' + total++, 23);
    }
    CHECK(total == 5 && send(accepted, "R", 1, 0) == 1, 24);
    CHECK(!shutdown(accepted, 1) && !closesocket(accepted), 25);
    CHECK(recv(client, part, 3, 0) == 1 && part[0] == 'R', 26);
    CHECK(!recv(client, part, 3, 0) && !closesocket(client), 27);
}
enum { Length = 9311 };
static char payload[Length];
static char number(unsigned i, W tag) {
    return (char)(i * 131 + (i >> 8) + tag);
}
static void together(int server, W tag) {
    Addr address = local(42817);
    H ready = CreateEventW(0, 1, 0, L"IBoxStreamReady");
    CHECK(ready, 30);
    if (server) {
        S listener = start_server(&address);
        CHECK(SetEvent(ready), 31);
        S peer = accept(listener, 0, 0);
        CHECK(peer != BAD && !closesocket(listener), 32);
        unsigned total = 0;
        while (total < Length) {
            int n = recv(peer, payload + total, Length - total, 0);
            CHECK(n > 0 && (unsigned)n <= Length - total, 33);
            total += n;
        }
        CHECK(!recv(peer, payload, 1, 0), 34);
        for (unsigned i = 0; i < Length; ++i)
            CHECK(payload[i] == number(i, tag), 35);
        CHECK(send(peer, payload + 7229, 1, 0) == 1 && !shutdown(peer, 1), 36);
        CHECK(!closesocket(peer), 37);
    } else {
        CHECK(!WaitForSingleObject(ready, 4000), 40);
        S client = dial(&address);
        for (unsigned i = 0; i < Length; ++i)
            payload[i] = number(i, tag);
        unsigned total = 0;
        while (total < Length) {
            int n = send(client, payload + total, Length - total, 0);
            CHECK(n > 0 && (unsigned)n <= Length - total, 41);
            total += n;
        }
        CHECK(!shutdown(client, 1), 42);
        CHECK(send(client, payload, 1, 0) == -1 && WSAGetLastError() == 10058, 43);
        CHECK(recv(client, payload, 1, 0) == 1 && payload[0] == number(7229, tag), 44);
        CHECK(!recv(client, payload, 1, 0) && !closesocket(client), 45);
    }
    CHECK(CloseHandle(ready), 46);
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
    else
        self_test();
    CHECK(!WSACleanup(), 2);
    ExitProcess(0);
}
