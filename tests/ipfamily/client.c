// Check table identity and resource lifetime on the virtual station only.
typedef unsigned long long Q;
typedef unsigned long D;
typedef unsigned short W;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
#include "row.h"
#include "../ifmeter/rows.h"
#define CHECK(expr, n)                                                                             \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
static Interface adapter;
static FamilyRow row;
static void compare(const FamilyRow *p, const FamilyRow *q) {
    for (D i = 0; i < sizeof *p; ++i)
        CHECK(((const unsigned char *)p)[i] == ((const unsigned char *)q)[i], 1);
}
static void one(const FamilyRow *item, W family) {
    FamilyTable *specific = 0;
    CHECK(item->family == family && item->luid == adapter.luid && item->index == adapter.index, 2);
    CHECK(item->metric == 1 && item->mtu == adapter.mtu && item->connected, 3);
    CHECK(!item->advertising && !item->forwarding && !item->advertiseDefault &&
              !item->discovery && !item->linkLocal && item->disableDefault &&
              !item->neighbor && !item->router && !item->transmit && !item->receive,
          4);
    CHECK(item->minInterval == (family == 23 ? 200ul : 0ul) &&
              item->maxInterval == (family == 23 ? 600ul : 0ul),
          5);
    CHECK(!GetIpInterfaceTable(family, &specific) && specific && specific->count == 1, 6);
    compare(specific->rows, item);
    FreeMibTable(specific);
    InitializeIpInterfaceEntry(&row);
    row.family = family;
    row.index = adapter.index;
    CHECK(!GetIpInterfaceEntry(&row), 7);
    compare(&row, item);
    row.index = 999;
    CHECK(!GetIpInterfaceEntry(&row), 8);
    compare(&row, item);
    row.luid = ~0ull;
    CHECK(GetIpInterfaceEntry(&row) == 2 && row.luid == ~0ull && row.index == adapter.index, 9);
}
void start(void) {
    FamilyTable *all = 0;
    CHECK(GetIpInterfaceTable(7, &all) == 87 && !all && GetIpInterfaceTable(0, 0) == 87, 10);
    CHECK(GetIpInterfaceEntry(0) == 87 && GetIpInterfaceEntry(&row) == 87, 11);
    row.family = 2;
    CHECK(GetIpInterfaceEntry(&row) == 87, 12);
    row.family = 7;
    row.index = 1;
    CHECK(GetIpInterfaceEntry(&row) == 87, 13);
    row.family = 23;
    row.index = 2;
    CHECK(GetIpInterfaceEntry(&row) == 2 && row.index == 2, 14);
    adapter.index = 1;
    CHECK(!GetIfEntry2(&adapter), 15);
    CHECK(!GetIpInterfaceTable(0, &all) && all && all->count == 2, 16);
    one(all->rows, 2);
    one(all->rows + 1, 23);
    CHECK(all->rows[0].family == 2 && all->rows[1].family == 23, 17);
    FreeMibTable(all);
    ExitProcess(0);
}
