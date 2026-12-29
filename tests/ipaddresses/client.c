// Compare the public address and route views of the same loopback.
// Only the private guest checks the absence of other interfaces.
#include "../wsa/api.h"
typedef struct {
    W family, port;
    D v4;
    B v6[16];
    D scope;
} Address;
typedef struct {
    Address address;
    S luid;
    D index, prefix, suffix, valid, preferred;
    B length, skip;
    D state, scope;
    S created;
} Unicast;
typedef struct {
    D count;
    Unicast entries[1];
} Addresses;
typedef struct {
    S luid;
    D index;
    B body[92];
} Route;
_Static_assert(sizeof(Unicast) == 80 && __builtin_offsetof(Unicast, luid) == 32 &&
               __builtin_offsetof(Unicast, state) == 64 && __builtin_offsetof(Unicast, created) == 72 &&
               __builtin_offsetof(Addresses, entries) == 8 && sizeof(Route) == 104, "IP Helper ABI");
API void InitializeUnicastIpAddressEntry(Unicast *);
API D GetUnicastIpAddressTable(W, Addresses **);
API D GetUnicastIpAddressEntry(Unicast *);
API void FreeMibTable(void *);
API D GetBestRoute2(S *, D, const Address *, const Address *, D, Route *, Address *);
static int loop(const Address *p, W af) {
    if (p->family != af)
        return 0;
    if (af == 2)
        return p->v4 == 0x0100007f;
    for (D i = 0; i < 15; ++i)
        if (p->v6[i])
            return 0;
    return p->v6[15] == 1;
}
static Unicast row;
static Route route;
static S created;
static void check(Addresses *all, W af, int private) {
    Addresses *selected = 0;
    CHECK(!GetUnicastIpAddressTable(af, &selected) && selected && selected->count && selected != all, 5);
    Unicast *address = 0;
    for (D i = 0; i < selected->count; i++) {
        Unicast *p = &selected->entries[i];
        CHECK(p->address.family == af, 6);
        if (loop(&p->address, af))
            address = p;
    }
    CHECK(address && address->index && address->luid, 7);
    InitializeUnicastIpAddressEntry(&row);
    CHECK(row.prefix == 16 && row.suffix == 16 && !row.skip && !row.luid && !row.index &&
          row.valid == ~0u && row.preferred == ~0u, 8);
    row.index = address->index;
    row.address.family = af;
    if (af == 2)
        row.address.v4 = 0x0100007f;
    else
        row.address.v6[15] = 1;
    CHECK(!GetUnicastIpAddressEntry(&row) && row.luid == address->luid, 9);
    row.index = 0;
    CHECK(!GetUnicastIpAddressEntry(&row) && row.index == address->index, 10);
    Address source;
    CHECK(!GetBestRoute2(&row.luid, 0, 0, &row.address, 0, &route, &source) &&
          route.index == row.index && route.luid == row.luid && loop(&source, af), 11);
    if (private) {
        CHECK(selected->count == 1 && row.index == 1 && !row.skip && row.state == 4, 12);
        CHECK(row.created && row.created == address->created && (!created || created == row.created), 13);
        created = row.created;
        CHECK(row.length == (af == 2 ? 32 : 128) && row.prefix == 2 && row.suffix == 2, 14);
        row.index = 18;
        CHECK(!GetUnicastIpAddressEntry(&row) && row.index == 1, 15);
        row.luid++;
        CHECK(GetUnicastIpAddressEntry(&row) == 2, 16);
        row.luid = 0;
        if (af == 2)
            row.address.v4 = 0x026433c6;
        else
            row.address.v6[15] = 2;
        CHECK(GetUnicastIpAddressEntry(&row) == 1168 && !row.luid, 17);
        if (af == 2)
            row.address.v4 = 0x010000e0;
        else
            row.address.v6[0] = 255;
        CHECK(GetUnicastIpAddressEntry(&row) == 87, 18);
        CHECK(loop(&address->address, af), 19);
    }
    FreeMibTable(selected);
}
void start(void) {
    const W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        n++;
    int private = n > 8;
    for (D i = 0; i < 8 && private; i++)
        private = cmd[n - 8 + i] == L" private"[i];
    Addresses *all = 0;
    CHECK(!GetUnicastIpAddressTable(0, &all) && all && all->count >= 2, 1);
    if (private) {
        CHECK(all->count == 2 && GetUnicastIpAddressTable(2, 0) == 87, 2);
        CHECK(GetUnicastIpAddressEntry(0) == 87 && GetUnicastIpAddressEntry(&row) == 87, 3);
        CHECK(loop(&all->entries[0].address, 2) && loop(&all->entries[1].address, 23), 4);
    }
    check(all, 2, private);
    check(all, 23, private);
    FreeMibTable(all);
    ExitProcess(0);
}
