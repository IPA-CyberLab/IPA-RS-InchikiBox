#include "../logwrite/log.h"
static B buf[1200] __attribute__((aligned(8)));
static int equal(const void *bytes, const void *expected, D n) {
    const B *a = bytes, *b = expected;
    for (D i = 0; i < n; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}
static Record *inspect(D offset, D total, D number) {
    CHECK(offset + sizeof(Record) <= total && !(offset & 3), 10);
    Record *r = (Record *)(buf + offset);
    CHECK(r->length >= 64 && !(r->length & 3) && r->length <= total - offset, 11);
    CHECK(r->length == *(D *)(buf + offset + r->length - 4) && r->signature == 0x654c664c, 12);
    CHECK(r->number == number && r->generated && r->generated <= r->written, 13);
    CHECK(!r->sidSize && !r->flags && !r->closing, 14);
    CHECK(r->texts >= sizeof(Record) && r->texts <= r->raw && r->raw <= r->length - 4, 15);
    CHECK(r->rawSize <= r->length - 4 - r->raw, 16);
    return r;
}
static D only_one(H h) {
    D actual = 123, needed = 0;
    buf[0] = 0xa5;
    CHECK(!ReadEventLogW(h, 5, 17, buf, 1, &actual, &needed) && GetLastError() == 122, 17);
    CHECK(!actual && needed >= 96 && needed < sizeof buf && buf[0] == 0xa5, 18);
    D exact = needed;
    buf[exact] = 0xd1;
    CHECK(ReadEventLogW(h, 5, 99, buf, exact, &actual, &needed) && actual == exact, 19);
    Record *r = inspect(0, actual, 1);
    CHECK(r->length == actual && buf[exact] == 0xd1 && r->id == 0x400021ab && r->type == 4, 20);
    CHECK(r->count == 3 && r->category == 19 && r->rawSize == Packet, 21);
    W station[32];
    D n = 32;
    CHECK(GetComputerNameW(station, &n) && n == 15, 22);
    CHECK(equal(r + 1, L"東京", 6) && equal(buf + sizeof(Record) + 6, station, (n + 1) * 2), 23);
    CHECK(r->raw - r->texts == 16 && equal(buf + r->texts, L"東京\0\0ABC", 16), 24);
    CHECK(WriteFile(GetStdHandle(-11), buf + r->raw, Packet, &n, 0) && n == Packet, 25);
    return actual;
}
static void tail(H h) {
    D n, need;
    CHECK(ReadEventLogA(h, 5, 11, buf, sizeof buf, &n, &need), 26);
    Record *r = inspect(0, n, 2);
    CHECK(r->type == 2 && r->id == 0x80000001u && r->category == 3 && r->count == 2, 27);
    CHECK(!r->rawSize && equal(r + 1, "Second", 7), 28);
    CHECK(r->raw - r->texts == 10 && equal(buf + r->texts, TokyoA "\0next", 10), 29);
    Record *end = inspect(r->length, n, 3);
    CHECK(r->length + end->length == n && end->id == 99 && end->type == 1 && !end->count, 30);
    CHECK(equal(end + 1, TokyoA, 5), 31);
    CHECK(!ReadEventLogW(h, 5, 0, buf, sizeof buf, &n, &need) && GetLastError() == 38 && !n, 32);
}
void start(void) {
    H ready = rendezvous(L"ログ準備"), written = rendezvous(L"ログ発行");
    H a = OpenEventLogW(0, L"Application"), b = OpenEventLogA(0, "aPpLiCaTiOn");
    CHECK(a && b, 33);
    D n = 29, needed = 0;
    CHECK(GetNumberOfEventLogRecords(a, &n) && !n && GetOldestEventLogRecord(a, &n) && !n, 34);
    CHECK(!ReadEventLogW(a, 5, 0, buf, sizeof buf, &n, &needed) && GetLastError() == 38, 35);
    signal(ready);
    await(written);
    CHECK(GetNumberOfEventLogRecords(a, &n) && n == 3 && GetOldestEventLogRecord(b, &n) && n == 1,
          36);
    D first = only_one(a);
    tail(a);
    CHECK(ReadEventLogW(b, 9, 0, buf, sizeof buf, &n, &needed), 37);
    D off = 0;
    for (D i = 3; i > 0; --i)
        off += inspect(off, n, i)->length;
    CHECK(off == n, 38);
    tail(b);
    CHECK(ReadEventLogA(a, 10, 2, buf, sizeof buf, &n, &needed), 39);
    Record *r = inspect(0, n, 2), *one = inspect(r->length, n, 1);
    CHECK(r->length + one->length == n && one->rawSize == Packet && one->length < first, 40);
    CHECK(one->raw - one->texts == 10 && equal((B *)one + one->texts, TokyoA "\0\0ABC", 10), 41);
    CHECK(!ReadEventLogA(a, 9, 0, buf, sizeof buf, &n, &needed) && GetLastError() == 38, 42);
    CHECK(!DeregisterEventSource(a) && GetLastError() == 6, 43);
    CHECK(CloseEventLog(b) && CloseEventLog(a), 44);
    CHECK(!GetNumberOfEventLogRecords(a, &n) && GetLastError() == 6, 45);
    signal(ready);
    finish(ready, written);
}
