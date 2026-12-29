// A read-only Windows route probe. It never opens a socket or alters a route.
#include "../wsa/api.h"
typedef struct {
    W family, port;
    D address;
    B ip6[16];
    D scope;
} Endpoint;
typedef struct {
    Endpoint address;
    B length;
} Prefix;
typedef struct {
    S luid;
    D index;
    Prefix dest;
    Endpoint next;
    B site;
    D valid, preferred, metric, protocol;
    B loopback, automatic, published, immortal;
    D age, origin;
} Route;
typedef struct {
    D count;
    Route rows[1];
} Table;
_Static_assert(sizeof(Route) == 104 && sizeof(Endpoint) == 28 && sizeof(Prefix) == 32 &&
               __builtin_offsetof(Route, next) == 44 && __builtin_offsetof(Route, protocol) == 88 &&
               __builtin_offsetof(Table, rows) == 8, "Windows route ABI");
API D GetIpForwardTable2(W, Table **);
API D GetIpForwardEntry2(Route *);
API void InitializeIpForwardEntry(Route *);
API D GetBestRoute2(const S *, D, const Endpoint *, const Endpoint *, D, Route *, Endpoint *);
API void FreeMibTable(void *);
API D ConvertInterfaceLuidToIndex(const S *, D *);
static Endpoint target, source;
static Route route;
static int loop(const Endpoint *p, W family) {
    if (p->family != family)
        return 0;
    if (family == 2)
        return p->address == 0x0100007f;
    for (D i = 0; i < 15; i++)
        if (p->ip6[i])
            return 0;
    return p->ip6[15] == 1;
}
static void verify(Table *all, W af, int private) {
    Table *specific = 0;
    CHECK(!GetIpForwardTable2(af, &specific) && specific && specific != all && specific->count, 3);
    CHECK(!private || specific->count == 1, 4);
    D bits = af == 2 ? 32 : 128;
    for (D i = 0; i < specific->count; i++)
        CHECK(specific->rows[i].dest.address.family == af, 5);
    Route *entry = 0;
    for (D i = 0; i < all->count; i++) {
        Route *r = &all->rows[i];
        if (loop(&r->dest.address, af) && r->dest.length == bits) {
            entry = r;
            break;
        }
    }
    CHECK(entry && entry->index && entry->luid && entry->next.family == af, 6);
    D index;
    CHECK(!ConvertInterfaceLuidToIndex(&entry->luid, &index) && index == entry->index, 7);
    CHECK(!GetIpForwardEntry2(entry) && entry->index == index && loop(&entry->dest.address, af), 8);
    target.family = af;
    target.address = af == 2 ? 0x0100007f : 0;
    target.ip6[15] = af == 2 ? 0 : 1;
    CHECK(!GetBestRoute2(&entry->luid, 0, 0, &target, 0, &route, &source), 9);
    CHECK(route.luid == entry->luid && route.index == index && loop(&source, af), 10);
    CHECK(!GetBestRoute2(0, index, &target, &target, 0, &route, &source) && loop(&source, af), 11);
    if (private) {
        CHECK(index == 1 && route.loopback && route.immortal && route.protocol == 2 &&
              route.origin == 1 && route.valid == ~0u && route.preferred == ~0u, 12);
        entry->index = 99;
        CHECK(!GetIpForwardEntry2(entry) && entry->index == index, 13);
        entry->luid = 0;
        CHECK(!GetIpForwardEntry2(entry) && entry->luid, 14);
        entry->luid++;
        CHECK(GetIpForwardEntry2(entry) == 1168, 15);
        CHECK(GetBestRoute2(&entry->luid, index, 0, &target, 0, &route, &source) == 2, 16);
        entry->luid--;
        entry->dest.length = bits + 1;
        CHECK(GetIpForwardEntry2(entry) == 87, 17);
        entry->dest.length = bits - 1;
        CHECK(GetIpForwardEntry2(entry) == 1168, 18);
        entry->dest.length = bits;
        entry->next.family = 0;
        CHECK(GetIpForwardEntry2(entry) == 87, 19);
        CHECK(specific->rows[0].next.family == af && specific->rows[0].dest.length == bits, 20);
        if (af == 2)
            target.address = 0x016433c6; // 198.51.100.1
        else
            target.ip6[15] = 2;
        route.index = 481;
        CHECK(GetBestRoute2(0, index, 0, &target, 0, &route, &source) == 1003 &&
              route.index == 481 && loop(&source, af), 21);
        CHECK(GetBestRoute2(0, index, &target, &source, 0, &route, &target) == 1003, 22);
        CHECK(GetBestRoute2(0, index, 0, &source, 4, &route, &target) == 50, 23);
    }
    FreeMibTable(specific);
}
void start(void) {
    const W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        n++;
    int private = n > 8;
    for (D i = 0; i < 8 && private; i++)
        private = cmd[n - 8 + i] == L" private"[i];
    InitializeIpForwardEntry(&route);
    CHECK(!route.index && !route.luid && route.valid == ~0u && route.preferred == ~0u, 1);
    Table *all = 0;
    CHECK(!GetIpForwardTable2(0, &all) && all && all->count >= 2, 2);
    if (private) {
        CHECK(route.loopback && route.automatic && route.published && route.immortal &&
              route.site == 255 && route.metric == ~0u && route.protocol == ~0u, 24);
        CHECK(all->count == 2 && GetIpForwardTable2(2, 0) == 87, 25);
        Table *scratch = all;
        CHECK(GetIpForwardTable2(99, &scratch) == 87 && scratch == all, 26);
        CHECK(GetIpForwardEntry2(0) == 87 && GetIpForwardEntry2(&route) == 87, 27);
        CHECK(GetBestRoute2(0, 0, 0, 0, 0, &route, &source) == 87, 28);
    }
    verify(all, 2, private);
    verify(all, 23, private);
    FreeMibTable(all);
    ExitProcess(0);
}
