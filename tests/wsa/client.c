#include "api.h"
// No arguments on Windows. All destinations are explicitly loopback.
static void self_test(void) {
    Addr here = local(0);
    int n = sizeof here;
    CHECK(here.ip == 0x0100007f && htons(0x1234) == 0x3412, 10);
    CHECK(ntohs(0x56ab) == 0xab56 && ntohl(0xf0e1d2c3) == 0xc3d2e1f0, 11);
    S server = socket(2, 2, 17), client = socket(2, 2, 0);
    CHECK(server != BAD && client != BAD && server != client, 12);
    CHECK(!bind(server, &here, 16) && !getsockname(server, &here, &n), 13);
    CHECK(n == 16 && here.family == 2 && here.ip == 0x0100007f && here.port, 14);
    D mode = 1;
    CHECK(!ioctlsocket(server, 0x8004667e, &mode), 15);
    char buffer[10];
    CHECK(recv(server, buffer, 10, 0) == -1 && WSAGetLastError() == 10035, 16);
    mode = 0;
    CHECK(!ioctlsocket(server, 0x8004667e, &mode), 17);
    CHECK(!connect(client, &here, 16), 18);
    Addr peer;
    CHECK(!getpeername(client, &peer, &n) && peer.port == here.port && peer.ip == here.ip, 19);
    CHECK(send(client, "ab\0de", 5, 0) == 5, 20);
    CHECK(recvfrom(server, buffer, 10, 2, &peer, &n) == 5, 21);
    CHECK(n == 16 && peer.ip == here.ip && peer.port && peer.port != here.port, 22);
    D available = 0;
    CHECK(!ioctlsocket(server, 0x4004667f, &available) && available == 5, 23);
    CHECK(recv(server, buffer, 10, 0) == 5 && buffer[0] == 'a' && !buffer[2] && buffer[4] == 'e', 24);
    CHECK(sendto(server, "echo", 4, 0, &peer, 16) == 4, 25);
    CHECK(recv(client, buffer, 3, 0) == -1 && WSAGetLastError() == 10040, 26);
    CHECK(send(client, "", 0, 0) == 0 && recv(server, buffer, 10, 0) == 0, 27);
    CHECK(!closesocket(client) && !closesocket(server), 28);
    CHECK(closesocket(client) == -1 && WSAGetLastError() == 10038, 29);
}
// Cooperative rendezvous in an InchikiBox --session, without a Linux port.
static void together(int listener, W tag) {
    Addr dst = local(42817);
    int n = sizeof dst;
    H ready = CreateEventW(0, 1, 0, L"IBoxUdpReady");
    S s = socket(2, 2, 17);
    CHECK(ready && s != BAD, 32);
    char data[67];
    for (int i = 0; i < 67; i++)
        data[i] = (char)(i ^ tag);
    if (listener) {
        CHECK(!bind(s, &dst, n) && SetEvent(ready), 33);
        CHECK(recvfrom(s, data, 67, 0, &dst, &n) == 67, 34);
        CHECK(dst.ip == 0x0100007f && dst.port != htons(42817), 35);
        for (int i = 0; i < 67; i++) {
            CHECK(data[i] == (char)(i ^ tag), 36);
            data[i] ^= 42;
        }
        CHECK(sendto(s, data, 67, 0, &dst, 16) == 67, 37);
    } else {
        CHECK(!WaitForSingleObject(ready, 3000) && !connect(s, &dst, n), 38);
        CHECK(send(s, data, 67, 0) == 67 && recv(s, data, 67, 0) == 67, 39);
        for (int i = 0; i < 67; i++)
            CHECK(data[i] == (char)(i ^ tag ^ 42), 40);
    }
    CHECK(!closesocket(s) && CloseHandle(ready), 41);
}
void start(void) {
    struct {
        Data d;
        D after;
    } w;
    w.after = 0x534f434b;
    CHECK(socket(2, 2, 17) == BAD && WSAGetLastError() == 10093, 1);
    CHECK(!WSAStartup(0x202, &w.d) && w.d.version == 0x202 && w.d.high == 0x202, 2);
    CHECK(w.after == 0x534f434b && w.d.text[0] && w.d.state[0], 3);
    CHECK(!WSAStartup(0x202, &w.d) && !WSACleanup(), 4);
    WSASetLastError(10061);
    CHECK(WSAGetLastError() == 10061, 5);
    const W *cmd = GetCommandLineW();
    int i = 0;
    while (cmd[i])
        i++;
    if (i > 3 && cmd[i - 3] == ' ' && (cmd[i - 2] == 'S' || cmd[i - 2] == 'C'))
        together(cmd[i - 2] == 'S', cmd[i - 1]);
    else
        self_test();
    CHECK(!WSACleanup(), 6);
    CHECK(WSACleanup() == -1 && WSAGetLastError() == 10093, 7);
    ExitProcess(0);
}
