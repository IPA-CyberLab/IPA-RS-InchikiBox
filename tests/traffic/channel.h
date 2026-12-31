// The same PE pair shares only Winsock loopback messages and named
// events. Neither peer can supply a host path, device or destination.
#include "../appdesk/api.h"
typedef U D;
typedef Word Q;
#include "../ifmeter/rows.h"
#include "../ipfamily/row.h"
#include "../ifname/api.h"
typedef struct {
    W version, high, limit, udp;
    H vendor;
    char text[257], state[129];
} Wsa;
typedef struct {
    W family, port;
    U v4;
    unsigned char v6[16];
    U scope;
} Endpoint;
typedef struct {
    U mask;
    int error[10];
} Notice;
_Static_assert(sizeof(Wsa) == 408 && sizeof(Endpoint) == 28 && sizeof(Notice) == 44, "Winsock");
API int WSAStartup(W, Wsa *);
API int WSACleanup(void);
API H WSACreateEvent(void);
API int WSACloseEvent(H);
API int WSAEventSelect(Q, H, int);
API int WSAEnumNetworkEvents(Q, H, Notice *);
API int WSAGetLastError(void);
API Q socket(int, int, int);
API int bind(Q, const Endpoint *, int);
API int connect(Q, const Endpoint *, int);
API int send(Q, const char *, int, int);
API int recv(Q, char *, int, int);
API int closesocket(Q);
API W htons(W);
API D GetBestInterface(D, D *);
#ifdef _M_ARM64
#define PEER L"x64"
enum { Origin = 528, LocalPort = 40512, PeerPort = 40511, Tint = 0x087364, Pale = 0xdff4ed };
#else
#define PEER L"ARM64"
enum { Origin = 32, LocalPort = 40511, PeerPort = 40512, Tint = 0x2050ba, Pale = 0xe7efff };
#endif
#define CAPTION L"通信モニター " ARCH
static H signals[3];
static Q channels[2];
static Interface adapter;
static W device[257];
static Wsa wsa;
static unsigned char packet[1024];
static U protocol, sizeChoice, count, sentCount, receivedCount;
static Q sentBytes, receivedBytes;
static const U sizes[] = {24, 256, 1024};
typedef struct {
    U ipv6, writing, bytes, sequence;
} Transfer;
static Transfer history[3];
static void snapshot(void) {
    CHECK(!GetIfEntry2(&adapter) && adapter.type == 24 && adapter.oper == 1, 10);
}
static void connect_pair(void) {
    CHECK(!WSAStartup(0x202, &wsa) && wsa.version == 0x202, 11);
    CHECK(!GetBestInterface(0x0100007f, &adapter.index) && adapter.index, 12);
    snapshot();
    CHECK(!ConvertInterfaceLuidToNameW(&adapter.luid, device, COUNT(device)), 13);
    signals[0] = CreateEventW(0, 1, 0, L"InchikiBox通信終了");
    H local = CreateEventW(0, 1, 0, L"InchikiBox通信準備" ARCH);
    H other = CreateEventW(0, 1, 0, L"InchikiBox通信準備" PEER);
    CHECK(local && other && signals[0], 14);
    for (int i = 0; i < 2; ++i) {
        FamilyRow row;
        InitializeIpInterfaceEntry(&row);
        row.family = i ? 23 : 2;
        row.luid = adapter.luid;
        CHECK(!GetIpInterfaceEntry(&row) && row.index == adapter.index && row.connected &&
                  row.mtu >= sizeof packet + 48,
              15);
        channels[i] = socket(row.family, 2, 17);
        CHECK(channels[i] != ~0ull, 16);
        Endpoint addr = {.family = row.family, .port = htons(LocalPort)};
        if (i)
            addr.v6[15] = 1;
        else
            addr.v4 = 0x0100007f;
        int n = i ? 28 : 16;
        CHECK(!bind(channels[i], &addr, n), 17);
        addr.port = htons(PeerPort);
        CHECK(!connect(channels[i], &addr, n), 18);
        signals[i + 1] = WSACreateEvent();
        CHECK(signals[i + 1] && !WSAEventSelect(channels[i], signals[i + 1], 1), 19);
    }
    CHECK(SetEvent(local) && !WaitForSingleObject(other, 6000), 20);
    CHECK(CloseHandle(local) && CloseHandle(other), 21);
}
static void close_pair(void) {
    for (int i = 0; i < 2; ++i)
        CHECK(!closesocket(channels[i]) && WSACloseEvent(signals[i + 1]), 22);
    CHECK(CloseHandle(signals[0]) && !WSACleanup(), 23);
}
static void record(U ipv6, U writing, U bytes, U sequence) {
    history[2] = history[1];
    history[1] = history[0];
    history[0] = (Transfer){ipv6, writing, bytes, sequence};
    if (count < COUNT(history))
        ++count;
    if (writing) {
        ++sentCount;
        sentBytes += bytes;
    } else {
        ++receivedCount;
        receivedBytes += bytes;
    }
    snapshot();
}
static unsigned char pattern(U i, U serial, U line) {
    return (unsigned char)(17 * i + 13 * serial + 3 * line);
}
static void transmit(U choice) {
    sizeChoice = choice;
    U len = sizes[choice], seq = sentCount + 1;
    for (U i = 0; i < 4; ++i)
        packet[i] = seq >> (8 * i);
    for (U i = 4; i < len; ++i)
        packet[i] = pattern(i, seq, protocol);
    CHECK(send(channels[protocol], (const char *)packet, len, 0) == (int)len, 24);
    record(protocol, 1, len, seq);
    refresh();
}
static void receive(U line) {
    Notice set;
    CHECK(!WSAEnumNetworkEvents(channels[line], signals[line + 1], &set) &&
              set.mask == 1 && !set.error[0],
          25);
    int len = recv(channels[line], (char *)packet, sizeof packet, 0);
    if (len == -1 && WSAGetLastError() == 10035)
        return;
    CHECK(len == 24 || len == 256 || len == 1024, 26);
    U seq = 0;
    for (U i = 0; i < 4; ++i)
        seq |= (U)packet[i] << (8 * i);
    for (U i = 4; i < (U)len; ++i)
        CHECK(packet[i] == pattern(i, seq, line), 27);
    record(line, 0, len, seq);
    refresh();
}
