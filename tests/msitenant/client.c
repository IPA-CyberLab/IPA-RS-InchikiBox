// Keep the positive and negative controls live throughout the other
// sessions' installs. Only this client communicates with the host test.
#include "api.h"
static void receive(B *buf, D n) {
    while (n) {
        D got = 0;
        CHECK(ReadFile(GetStdHandle(-10), buf, n, &got, 0) && got && got <= n, 10);
        n -= got;
        buf += got;
    }
}
static void output(const B *buf, D n) {
    D sent = 0;
    CHECK(WriteFile(GetStdHandle(-11), buf, n, &sent, 0) && sent == n, 11);
}
static void barrier(B ready, B go) {
    output(&ready, 1);
    B next;
    receive(&next, 1);
    CHECK(next == go, 12);
}
static S listen_port(W port) {
    Addr here = local(port);
    S fd = socket(2, 2, 17);
    D one = 1;
    CHECK(fd != BAD && !bind(fd, &here, sizeof here) && !ioctlsocket(fd, 0x8004667e, &one), 13);
    return fd;
}
static void readback(B id) {
    H f = CreateFileW(tag_name(adjacent(id), 'F'), 0x80000000, 1, 0, 3, 0x80, 0);
    CHECK(f == (H)BAD && GetLastError() == 2, 30);
    f = CreateFileW(tag_name(id, 'F'), 0x80000000, 1, 0, 3, 0x80, 0);
    D n = 0;
    B tag[TagBytes + 1];
    CHECK(f != (H)BAD && ReadFile(f, tag, sizeof tag, &n, 0) && n == TagBytes && CloseHandle(f),
          31);
    output(tag, n);
    ExitProcess(0);
}
void start(void) {
    B id, tag[TagBytes];
    receive(&id, 1);
    if (id >= 'a' && id < 'a' + SessionCount)
        readback(id - 'a' + 'A');
    CHECK(valid_id(id), 14);
    receive(tag, sizeof tag);
    H map = CreateFileMappingW((H)BAD, 0, 4, 0, 4096, L"IB_Scope_Channel");
    CHECK(map && GetLastError() != 183, 15);
    volatile B *channel = MapViewOfFile(map, 6, 0, 0, 4096);
    CHECK(channel != 0, 16);
    channel[0] = id;
    channel[1] = adjacent(id);
    for (D i = 0; i < TagBytes; i++)
        channel[2 + i] = tag[i];
    H private = CreateFileMappingW((H)BAD, 0, 4, 0, 4096, tag_name(id, 'M'));
    H timer = CreateWaitableTimerW(0, 1, tag_name(id, 'T'));
    CHECK(private && timer, 17);
    H file = CreateFileW(tag_name(id, 'F'), 0x40000000, 1, 0, 1, 0x80, 0);
    D n = 0;
    CHECK(file != (H)BAD && WriteFile(file, tag, TagBytes, &n, 0) && n == TagBytes &&
              CloseHandle(file),
          18);
    Data data;
    CHECK(!WSAStartup(0x202, &data), 19);
    S common = listen_port(CommonPort), isolated = listen_port(PrivatePort + id - 'A');
    barrier('R', 'G');
    D status = MsiInstallProductW(L"D:\\Package.msi", 0);
    CHECK(!status, 20);
    barrier('K', 'Q');
    CHECK(channel[10] == id && channel[11] == adjacent(id), 21);
    char buf[TagBytes];
    CHECK(recv(common, buf, TagBytes, 0) == TagBytes, 22);
    for (D i = 0; i < TagBytes; i++)
        CHECK(buf[i] == tag[i] && channel[i + 2] == tag[i], 23);
    CHECK(recv(common, buf, TagBytes, 0) == -1 && WSAGetLastError() == 10035, 24);
    CHECK(recv(isolated, buf, TagBytes, 0) == -1 && WSAGetLastError() == 10035, 25);
    CHECK(!closesocket(common) && !closesocket(isolated) && !WSACleanup(), 26);
    CHECK(UnmapViewOfFile((const void *)channel) && CloseHandle(map) && CloseHandle(timer) &&
              CloseHandle(private),
          27);
    output(tag, TagBytes);
    ExitProcess(0);
}
