// Only run against our session's isolated virtual adapter and loopback queues.
#include "../wsa/api.h"
typedef S Q;
#include "rows.h"
static struct {
    Q front;
    Interface row;
    Q back;
} info;
static W alias[257];
static Data wsa;
static void identity(Interface *r) {
    D index;
    B guid[16];
    CHECK(r->index == 1 && r->luid && r->alias[0] && r->description[0], 1);
    CHECK(!ConvertInterfaceLuidToIndex(&r->luid, &index) && index == r->index, 2);
    CHECK(!ConvertInterfaceLuidToGuid(&r->luid, guid), 3);
    for (D i = 0; i < 16; ++i)
        CHECK(guid[i] == r->guid[i], 4);
    CHECK(!ConvertInterfaceLuidToAlias(&r->luid, alias, 257), 5);
    for (D i = 0; i < 257; ++i) {
        CHECK(alias[i] == r->alias[i], 6);
        if (!alias[i])
            break;
    }
    CHECK(r->type == 24 && r->mtu == 4144 && !r->length && !r->flags && r->medium == 17, 7);
    CHECK(r->access == 1 && !r->direction && r->admin == 1 && r->oper == 1 &&
              r->media == 1 && r->connection == 1 && r->rxSpeed == BAD && r->txSpeed == BAD,
          8);
}
static void totals(Interface *r, Q bytes, Q packets, Q sent, Q count) {
    CHECK(r->in == bytes && r->inBytes == bytes && r->inPackets == packets, 9);
    CHECK(r->out == sent && r->outBytes == sent && r->outPackets == count, 10);
    CHECK(r->drops == count - packets && !r->inErrors && !r->outErrors && !r->outDrops &&
              !r->unknown && !r->queued && !r->outOther && !r->inOther,
          11);
}
void start(void) {
    info.front = info.back = 0x123456789abcdef0ull;
    Interface *row = &info.row;
    Interfaces *before = 0, *during = 0, *raw = 0;
    CHECK(GetIfEntry2(0) == 87 && GetIfEntry2(row) == 87 && GetIfTable2(0) == 87, 12);
    CHECK(GetIfTable2Ex(3, &before) == 87 && !before && GetIfEntry2Ex(1, row) == 87, 13);
    row->index = 99;
    CHECK(GetIfEntry2(row) == 2 && row->index == 99, 14);
    row->luid = BAD;
    row->index = 1;
    CHECK(GetIfEntry2(row) == 2 && row->luid == BAD, 15);
    row->luid = 0;
    CHECK(!GetIfEntry2(row), 16);
    identity(row);
    totals(row, 0, 0, 0, 0);
    CHECK(!GetIfTable2(&before) && before && before->count == 1, 17);
    identity(before->rows);
    CHECK(!WSAStartup(0x202, &wsa), 18);
    Q from = socket(2, 2, 17), to = socket(2, 2, 17);
    Addr a = local(42414), missing = local(42415);
    CHECK(from != BAD && to != BAD && !bind(to, &a, sizeof a), 19);
    CHECK(sendto(from, "test", 4, 0, &a, sizeof a) == 4, 20);
    CHECK(sendto(from, "", 0, 0, &a, sizeof a) == 0, 21);
    CHECK(sendto(from, "discard", 7, 0, &missing, sizeof missing) == 7, 22);
    char buf[8];
    CHECK(recv(to, buf, 8, 2) == 4 && buf[0] == 't', 23);
    row->index = 0;
    CHECK(!GetIfEntry2Ex(0, row) && row->index == 1, 24);
    totals(row, 4, 2, 11, 3);
    CHECK(!GetIfTable2Ex(0, &during) && during->count == 1 && during != before, 25);
    CHECK(recv(to, buf, 8, 0) == 4 && !recv(to, buf, 8, 0), 26);
    CHECK(sendto(from, "abcdef", 6, 0, &a, sizeof a) == 6, 27);
    CHECK(!closesocket(from) && !closesocket(to) && !WSACleanup(), 28);
    totals(before->rows, 0, 0, 0, 0);
    totals(during->rows, 4, 2, 11, 3);
    CHECK(!GetIfTable2Ex(1, &raw) && raw->count == 1, 29);
    totals(raw->rows, 10, 3, 17, 4);
    CHECK(!GetIfEntry2(row), 30);
    totals(row, 10, 3, 17, 4);
    CHECK(!GetIfEntry2Ex(2, row), 31);
    identity(row);
    totals(row, 0, 0, 0, 0);
    FreeMibTable(raw);
    FreeMibTable(during);
    FreeMibTable(before);
    FreeMibTable(0);
    for (D n = 0; n < 128; ++n) {
        CHECK(!GetIfTable2Ex(2, &raw) && raw && raw->count == 1, 32);
        totals(raw->rows, 0, 0, 0, 0);
        FreeMibTable(raw);
    }
    CHECK(info.front == info.back && info.back == 0x123456789abcdef0ull, 33);
    ExitProcess(0);
}
