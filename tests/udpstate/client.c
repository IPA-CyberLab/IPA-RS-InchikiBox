// Run only with our private virtual sockets. The tables must not contain
// sockets from the host, another station, an unbound endpoint or a TCP peer.
#include "../wsa/api.h"
typedef S Q;
#include "../udpfields/stats.h"
typedef struct {
    W family, port;
    D flow;
    B ip[16];
    D scope;
} Addr6;
typedef struct {
    D ip, port;
} Row;
typedef struct {
    B ip[16];
    D scope, port;
} Row6;
_Static_assert(sizeof(Addr6) == 28 && sizeof(Row6) == 24 && sizeof(Row) == 8, "UDP addresses");
API D GetUdpTable(void *, D *, int);
API D GetUdp6Table(void *, D *, int);
static struct {
    D count;
    Row rows[4];
} v4;
static struct {
    D count;
    Row6 rows[3];
} v6;
static Data data;
static Stats2 wide;
static void tally(D af, D in, D missing, D errors, D out, D bound) {
    Stats s;
    CHECK(!GetUdpStatisticsEx(&s, af), 1);
    CHECK(s.input == in && s.missing == missing && s.errors == errors && s.output == out &&
              s.bound == bound,
          2);
    CHECK(!GetUdpStatisticsEx2(&wide, af), 3);
    CHECK(wide.input == in && wide.missing == missing && wide.errors == errors &&
              wide.output == out && wide.bound == bound,
          4);
    if (af == 2) {
        s.input = ~in;
        CHECK(!GetUdpStatistics(&s) && s.input == in && s.output == out && s.bound == bound &&
                  s.missing == missing && s.errors == errors,
              5);
    }
}
static void tables(void) {
    D size = 0;
    CHECK(GetUdpTable(0, &size, 1) == 122 && size == 28, 6);
    size--;
    v4.count = 707;
    v4.rows[3].ip = 808;
    CHECK(GetUdpTable(&v4, &size, 1) == 122 && size == 28 && v4.count == 707, 7);
    CHECK(!GetUdpTable(&v4, &size, 1) && v4.count == 3 && v4.rows[3].ip == 808, 8);
    CHECK(!v4.rows[0].ip && v4.rows[0].port == htons(45000), 9);
    // The sorted order differs from comparing the network-order DWORDs.
    CHECK(v4.rows[1].ip == local(0).ip && v4.rows[1].port == htons(40959) &&
              v4.rows[2].ip == local(0).ip && v4.rows[2].port == htons(40960),
          10);
    size = 0;
    CHECK(GetUdp6Table(0, &size, 1) == 122 && size == 52, 11);
    v6.rows[2].scope = 717;
    CHECK(!GetUdp6Table(&v6, &size, 1) && v6.count == 2 && v6.rows[2].scope == 717, 12);
    for (D i = 0; i < 16; ++i)
        CHECK(!v6.rows[0].ip[i] && v6.rows[1].ip[i] == (i == 15), 13);
    CHECK(!v6.rows[0].scope && !v6.rows[1].scope && v6.rows[0].port == htons(45000) &&
              v6.rows[1].port == htons(40960),
          14);
}
void start(void) {
    CHECK(!WSAStartup(0x202, &data), 15);
    CHECK(GetUdpTable(0, 0, 0) == 87 && GetUdp6Table(0, 0, 1) == 87, 16);
    CHECK(GetUdpStatistics(0) == 87 && GetUdpStatisticsEx2(&wide, 0xffffffffu) == 50, 17);
    S a = socket(2, 2, 17), b = socket(2, 2, 17), c = socket(2, 2, 17);
    S d = socket(23, 2, 17), e = socket(23, 2, 17), stream = socket(2, 1, 6);
    CHECK(a != BAD && b != BAD && c != BAD && d != BAD && e != BAD && stream != BAD, 18);
    Addr high = local(40960), low = local(40959), any = local(45000), missing = local(41000);
    any.ip = 0;
    CHECK(!bind(stream, &high, sizeof high), 19);
    tally(2, 0, 0, 0, 0, 0);
    tally(23, 0, 0, 0, 0, 0);
    CHECK(!bind(a, &high, 16) && !bind(b, &low, 16) && !bind(c, &any, 16), 20);
    Addr6 six = {23, htons(40960), 0, {0}, 0}, all = {23, htons(45000), 0, {0}, 0};
    six.ip[15] = 1;
    CHECK(!bind(d, (const Addr *)&six, 28) && !bind(e, (const Addr *)&all, 28), 21);
    tables();
    CHECK(sendto(a, "x", 1, 0, &missing, 16) == 1, 22);
    for (D i = 0; i < 9; ++i)
        CHECK(sendto(a, "y", 1, 0, &low, 16) == 1, 23);
    tally(2, 8, 1, 1, 10, 3);
    tally(23, 0, 0, 0, 0, 2);
    char byte;
    CHECK(recv(b, &byte, 1, 2) == 1 && byte == 'y' && recv(b, &byte, 1, 0) == 1, 24);
    CHECK(!connect(e, (const Addr *)&six, 28) && !send(e, "", 0, 0), 25);
    tally(23, 1, 0, 0, 1, 2);
    // Both widths must read the correct family even with nonzero high bits.
    tally(0x10002, 8, 1, 1, 10, 3);
    tally(0x10017, 1, 0, 0, 1, 2);
    CHECK(!recv(d, &byte, 1, 0), 26);
    tally(2, 8, 1, 1, 10, 3);
    D size = sizeof v6;
    CHECK(!GetUdp6Table(&v6, &size, 1) && v6.rows[0].ip[15] == 1 && v6.rows[1].ip[15] == 1 &&
              v6.rows[0].port == htons(40960),
          27);
    CHECK(!closesocket(e) && !closesocket(d) && !closesocket(c) && !closesocket(b) &&
              !closesocket(a) && !closesocket(stream) && !WSACleanup(),
          28);
    tally(2, 8, 1, 1, 10, 0);
    tally(23, 1, 0, 0, 1, 0);
    size = 4;
    v4.rows[0].ip = 522;
    CHECK(!GetUdpTable(&v4, &size, 0) && !v4.count && v4.rows[0].ip == 522, 29);
    CHECK(!GetUdp6Table(&v6, &size, 0) && !v6.count, 30);
    ExitProcess(0);
}
