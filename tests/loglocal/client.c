#include "../logwrite/log.h"
static B buf[8192] __attribute__((aligned(8)));
static void invalid(H s, H r) {
    D n, need;
    CHECK(!OpenEventLogW(L"other", L"Application") && GetLastError() == 50, 1);
    CHECK(!OpenEventLogW(0, L"Security") && GetLastError() == 5, 2);
    CHECK(!RegisterEventSourceA(0, "SYSTEM") && GetLastError() == 5, 3);
    CHECK(!RegisterEventSourceA(0, "Security") && GetLastError() == 5, 4);
    CHECK(!ReportEventW(r, 4, 0, 0, 0, 0, 0, 0, 0) && GetLastError() == 6, 5);
    CHECK(!ReportEventW(s, 3, 0, 0, 0, 0, 0, 0, 0) && GetLastError() == 87, 6);
    CHECK(!ReportEventW(s, 4, 0, 0, 0, 1, 0, 0, 0) && GetLastError() == 87, 7);
    CHECK(!ReportEventW(s, 4, 0, 0, 0, 0, 1, 0, 0) && GetLastError() == 87, 8);
    CHECK(!ReportEventW(s, 4, 0, 0, 0, 0, 4096, 0, buf) && GetLastError() == 87, 9);
    const W *bad[] = {L"X", 0};
    CHECK(!ReportEventW(s, 4, 0, 0, 0, 2, 0, bad, 0) && GetLastError() == 87, 10);
    CHECK(!ReadEventLogW(r, 7, 0, buf, 64, &n, &need) && GetLastError() == 87, 11);
    CHECK(!ReadEventLogW(r, 5, 0, buf, 0x80000, &n, &need) && GetLastError() == 87, 12);
    CHECK(!GetNumberOfEventLogRecords(s, &n) && GetLastError() == 6, 13);
    CHECK(GetNumberOfEventLogRecords(r, &n) && !n, 14);
}
static void rollover(H s, H r) {
    D n = 0, need = 0;
    for (D i = 1; i <= 20; i++)
        CHECK(ReportEventW(s, 4, 0, i, 0, 0, 1, 0, &i), 20);
    CHECK(GetOldestEventLogRecord(r, &n) && n == 5, 21);
    CHECK(GetNumberOfEventLogRecords(r, &n) && n == 16, 22);
    CHECK(!ReadEventLogW(r, 6, 4, buf, sizeof buf, &n, &need) && GetLastError() == 87, 23);
    CHECK(!ReadEventLogA(r, 5, 0, buf, 0, &n, &need) && GetLastError() == 122 && !n && need >= 64,
          24);
    D size = need;
    CHECK(ReadEventLogA(r, 5, 0, buf, 2 * size - 1, &n, &need) && n == size, 25);
    Record *first = (Record *)buf;
    CHECK(first->number == 5 && first->id == 5 && first->rawSize == 1 && buf[first->raw] == 5, 26);
    CHECK(ReadEventLogW(r, 5, 0, buf, sizeof buf, &n, &need), 27);
    D used = 0;
    for (D i = 6; i <= 20; i++) {
        CHECK(used + 64 <= n, 28);
        Record *rec = (Record *)(buf + used);
        CHECK(rec->id == i && rec->number == i && rec->length >= 64 && rec->length <= n - used, 29);
        CHECK(rec->rawSize == 1 && rec->raw < rec->length && buf[used + rec->raw] == i, 30);
        used += rec->length;
    }
    CHECK(used == n && !ReadEventLogW(r, 5, 0, buf, sizeof buf, &n, &need) && GetLastError() == 38,
          31);
    CHECK(ReportEventW(s, 0, 0, 777, 0, 0, 0, 0, 0), 32);
    CHECK(ReadEventLogW(r, 5, 0, buf, sizeof buf, &n, &need) && first->number == 21 &&
              first->id == 777,
          33);
    CHECK(GetOldestEventLogRecord(r, &n) && n == 6, 34);
    H system = OpenEventLogW(0, L"System");
    CHECK(system && GetNumberOfEventLogRecords(system, &n) && !n && CloseEventLog(system), 35);
}
void start(void) {
    H s = RegisterEventSourceA(0, "client");
    H r = OpenEventLogW(0, L"unregistered");
    CHECK(s && r, 40);
    invalid(s, r);
    rollover(s, r);
    CHECK(DeregisterEventSource(s) && CloseEventLog(r), 41);
    D n, need;
    for (D i = 0; i < 80; i++) {
        H next = OpenEventLogW(0, L"Application");
        CHECK(next && next != r && !GetOldestEventLogRecord(r, &n) && GetLastError() == 6, 42);
        CHECK(ReadEventLogW(next, 9, 0, buf, 144, &n, &need) && ((Record *)buf)->number == 21, 43);
        CHECK(CloseEventLog(next), 44);
        r = next;
    }
    ExitProcess(0);
}
