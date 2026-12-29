#include "../wsa/api.h"
typedef struct {
    Addr *p;
    int size;
} SockAddr;
typedef struct Unicast {
    D length, flags;
    struct Unicast *next;
    SockAddr address;
    D origin, suffix, dad, valid, preferred, lease;
    B bits;
} Unicast;
typedef struct Prefix {
    D length, flags;
    struct Prefix *next;
    SockAddr address;
    D bits;
} Prefix;
typedef struct Adapter {
    D length, index;
    struct Adapter *next;
    char *name;
    Unicast *unicast;
    void *anycast, *multicast, *dns;
    W *suffix, *description, *friendly;
    B phys[8];
    D physical, flags, mtu, kind, up, v6, zones[16];
    Prefix *prefix;
    S tx, rx;
    void *wins, *gateway;
    D v4metric, v6metric;
    S luid;
    SockAddr dhcp;
    D compartment;
    B guid[16];
    D connection, tunnel;
    SockAddr v6dhcp;
    B duid[130];
    D length6, iaid;
    void *names;
} Adapter;
typedef struct {
    D address, index, mask, broadcast, size;
    W unused, kind;
} Row;
typedef struct {
    D count;
    Row rows[];
} Table;
typedef struct {
    D level, cost;
    B near_limit, over_limit, roaming;
} Hint;
_Static_assert(sizeof(Unicast) == 64 && sizeof(Prefix) == 40, "address");
_Static_assert(sizeof(Adapter) == 448 && __builtin_offsetof(Adapter, luid) == 224, "adapter");
_Static_assert(sizeof(Hint) == 12 && sizeof(Row) == 24, "hint");
API D GetAdaptersAddresses(D, D, void *, Adapter *, D *);
API D GetIpAddrTable(Table *, D *, int);
API D GetNetworkParams(void *, D *);
API D GetBestInterface(D, D *);
API D GetBestInterfaceEx(Addr *, D *);
API D GetNumberOfInterfaces(D *);
API D ConvertInterfaceIndexToLuid(D, S *);
API D ConvertInterfaceLuidToIndex(S *, D *);
API D ConvertInterfaceLuidToAlias(S *, W *, S);
API D ConvertInterfaceAliasToLuid(const W *, S *);
API D ConvertInterfaceLuidToGuid(S *, B *);
API D ConvertInterfaceGuidToLuid(B *, S *);
API D GetNetworkConnectivityHint(Hint *);
API D GetNetworkConnectivityHintForInterface(D, Hint *);
static union {
    S align;
    B space[131072];
} storage;
static W alias[257], computer[16];
static B guid[16];
API int GetComputerNameW(W *, D *);
static Adapter *scan(void) {
    D length = 0;
    CHECK(GetAdaptersAddresses(2, 16, 0, 0, &length) == 111 && length >= sizeof(Adapter), 1);
    CHECK(length < sizeof(storage.space), 2);
    Adapter *head = (Adapter *)storage.space;
    length = sizeof(storage.space);
    CHECK(!GetAdaptersAddresses(2, 16, 0, head, &length), 3);
    for (Adapter *p = head; p; p = p->next) {
        if (p->kind != 24)
            continue;
        for (Unicast *u = p->unicast; u; u = u->next) {
            if (u->address.size == 16 && u->address.p->family == 2 &&
                u->address.p->ip == 0x0100007f)
                return p;
        }
    }
    ExitProcess(4);
}
static void info(Adapter *p) {
    CHECK(p->length >= 232 && p->index && p->mtu && p->up == 1, 5);
    CHECK(p->friendly && *p->friendly && p->name && *p->name, 6);
    S id = 0, back = 0;
    D index = 0;
    CHECK(!ConvertInterfaceIndexToLuid(p->index, &id) && id && id == p->luid, 7);
    CHECK((id >> 48) == 24, 8);
    CHECK(!ConvertInterfaceLuidToIndex(&id, &index) && index == p->index, 9);
    CHECK(!ConvertInterfaceLuidToAlias(&id, alias, 257), 10);
    CHECK(!ConvertInterfaceAliasToLuid(alias, &back) && id == back, 11);
    CHECK(!ConvertInterfaceLuidToGuid(&id, guid), 12);
    back = 0;
    CHECK(!ConvertInterfaceGuidToLuid(guid, &back) && id == back, 13);
    D n = 0;
    CHECK(!GetNumberOfInterfaces(&n) && n, 14);
    Addr local = {2, 0, 0x0100007f};
    index = 0;
    CHECK(!GetBestInterface(local.ip, &index) && index == p->index, 15);
    index = 0;
    CHECK(!GetBestInterfaceEx(&local, &index) && index == p->index, 16);
    Hint hint;
    CHECK(!GetNetworkConnectivityHint(&hint) && hint.level <= 5 && hint.cost <= 3, 17);
}
static void table(D index) {
    D n = 0;
    CHECK(GetIpAddrTable(0, &n, 1) == 122 && n >= sizeof(Table) + sizeof(Row), 18);
    n = sizeof(storage.space);
    Table *t = (Table *)storage.space;
    CHECK(!GetIpAddrTable(t, &n, 1), 19);
    for (D i = 0; i < t->count; ++i) {
        if (t->rows[i].index == index && t->rows[i].address == 0x0100007f)
            return;
    }
    ExitProcess(20);
}
static void params(int local) {
    D n = 0;
    CHECK(GetNetworkParams(0, &n) == 111 && n >= 600, 21);
    n = sizeof(storage.space);
    CHECK(!GetNetworkParams(storage.space, &n) && storage.space[0], 22);
    if (local) {
        n = 16;
        CHECK(GetComputerNameW(computer, &n) && n == 15, 23);
        for (D i = 0; i <= n; ++i)
            CHECK(computer[i] == storage.space[i], 24);
        CHECK(!storage.space[132] && !storage.space[592], 25);
    }
}
static void private_checks(Adapter *p) {
    CHECK(p->length == 448 && !p->next && p->prefix && p->unicast, 30);
    CHECK(p->prefix->bits == 32 && p->unicast->bits == 32, 31);
    CHECK(p->prefix->address.p->ip == 0x0100007f && !p->gateway && !p->dns, 32);
    D index = 999;
    CHECK(GetBestInterface(0x010200c0, &index) && index == 999, 33);
    Hint h;
    CHECK(!GetNetworkConnectivityHintForInterface(p->index, &h) && h.level == 1, 34);
    CHECK(GetNetworkConnectivityHintForInterface(0x10001, &h) != 0, 35);
    S id = 1;
    CHECK(ConvertInterfaceIndexToLuid(999, &id) != 0 && !id, 36);
    id = p->luid;
    alias[0] = 0xcafe;
    CHECK(ConvertInterfaceLuidToAlias(&id, alias, 1) == 8 && alias[0] == 0xcafe, 37);
    guid[1] ^= 1;
    CHECK(ConvertInterfaceGuidToLuid(guid, &id) && !id, 38);
    D size = 0;
    CHECK(GetAdaptersAddresses(0, 33, 0, 0, &size) == 111 && size < sizeof(storage.space), 39);
    B *b = storage.space;
    b[0] = b[size] = 0xa5;
    --size;
    CHECK(GetAdaptersAddresses(0, 33, 0, p, &size) == 111 && b[0] == 0xa5, 40);
    CHECK(!GetAdaptersAddresses(0, 33, 0, p, &size) && b[size] == 0xa5, 41);
    CHECK(!p->unicast && !p->prefix && !p->friendly && p->description && p->name[38] == 0, 42);
    CHECK(GetAdaptersAddresses(23, 0, 0, 0, &size) == 111 && size > sizeof(Adapter), 43);
    CHECK(GetAdaptersAddresses(0, 0, 0, 0, 0) == 87, 44);
    CHECK(GetAdaptersAddresses(0, 0, p, p, &size) == 87, 45);
}
typedef struct {
    W family, port;
    D flow;
    B ip[16];
    D scope;
} Addr6;
_Static_assert(sizeof(Addr6) == 28, "sockaddr_in6");
static int loop6(SockAddr a) {
    if (!a.p || a.size != 28 || a.p->family != 23)
        return 0;
    Addr6 *v = (Addr6 *)a.p;
    for (D i = 0; i < 15; i++)
        if (v->ip[i])
            return 0;
    return v->ip[15] == 1;
}
static void ipv6(int local) {
    D size = 0;
    CHECK(GetAdaptersAddresses(23, 16, 0, 0, &size) == 111 && size < sizeof storage, 50);
    Adapter *p = (Adapter *)storage.space;
    size = sizeof storage;
    CHECK(!GetAdaptersAddresses(23, 16, 0, p, &size), 51);
    D index = 0;
    for (Adapter *a = p; a; a = a->next) {
        if (a->kind != 24)
            continue;
        for (Unicast *u = a->unicast; u; u = u->next)
            if (loop6(u->address) && u->bits == 128)
                index = a->v6;
    }
    CHECK(index, 52);
    Addr6 addr = {.family = 23};
    addr.ip[15] = 1;
    D route = 0;
    CHECK(!GetBestInterfaceEx((Addr *)&addr, &route) && route == index, 53);
    if (!local)
        return;
    CHECK(p->index == index && p->up == 1 && (p->flags & 0x180) == 0x180 && p->v6metric, 54);
    CHECK(p->unicast && !p->unicast->next && loop6(p->unicast->address), 55);
    CHECK(p->prefix && !p->prefix->next && p->prefix->bits == 128 && loop6(p->prefix->address), 56);
    route = 999;
    addr.flow = 1;
    CHECK(GetBestInterfaceEx((Addr *)&addr, &route) == 50 && route == 999, 57);
    addr.flow = 0;
    addr.scope = index;
    CHECK(GetBestInterfaceEx((Addr *)&addr, &route) == 1003 && route == 999, 58);
    addr.scope = 0;
    addr.ip[15] = 2;
    CHECK(GetBestInterfaceEx((Addr *)&addr, &route) == 1003 && route == 999, 59);
    addr.ip[15] = 1;
    addr.ip[10] = addr.ip[11] = 255;
    addr.ip[12] = 127;
    CHECK(GetBestInterfaceEx((Addr *)&addr, &route) == 1003 && route == 999, 60);
    size = 0;
    CHECK(GetAdaptersAddresses(0, 16, 0, 0, &size) == 111 && size && size < sizeof storage, 61);
    storage.space[0] = storage.space[size] = 0xa5;
    D need = size--;
    CHECK(GetAdaptersAddresses(0, 16, 0, p, &size) == 111 && size == need && storage.space[0] == 0xa5, 62);
    CHECK(!GetAdaptersAddresses(0, 16, 0, p, &size) && storage.space[need] == 0xa5, 63);
    Unicast *u = p->unicast;
    Prefix *r = p->prefix;
    CHECK(u && u->bits == 32 && u->address.p->ip == 0x0100007f && u->next && !u->next->next &&
              u->next->bits == 128 && loop6(u->next->address),
          64);
    CHECK(r && r->bits == 32 && r->address.p->ip == 0x0100007f && r->next && !r->next->next &&
              r->next->bits == 128 && loop6(r->next->address),
          65);
    size = sizeof storage;
    CHECK(!GetAdaptersAddresses(23, 17, 0, p, &size) && !p->unicast && p->prefix &&
              loop6(p->prefix->address) && !p->prefix->next,
          66);
}
void start(void) {
    const W *cmd = GetCommandLineW();
    unsigned end = 0;
    while (cmd[end])
        ++end;
    int local = end > 8;
    for (unsigned i = 0; i < 8 && local; ++i)
        local = cmd[end - 8 + i] == L" private"[i];
    Adapter *p = scan();
    D index = p->index;
    info(p);
    if (local)
        private_checks(p);
    ipv6(local);
    table(index);
    params(local);
    ExitProcess(0);
}
