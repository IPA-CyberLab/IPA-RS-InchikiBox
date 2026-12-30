// Release the other process *after* the wait has been registered. No
// assumptions about either interpreter's speed or the host scheduler.
#include "../logwrite/log.h"
API D SignalObjectAndWait(H, H, D, int);
API int NotifyChangeEventLog(H, H);
API H OpenEventW(D, int, const W *);
static union {
    Record record;
    B bytes[256];
} item;
void start(void) {
    H ready = rendezvous(L"購読"), done = rendezvous(L"完了");
    H reader = OpenEventLogW(0, L"Application"), log = RegisterEventSourceW(0, L"操作");
    H target = CreateEventW(0, 1, 0, L"通知");
    H query = OpenEventW(0x100000, 0, L"通知");
    CHECK(reader && log && target && query, 1);
    CHECK(!NotifyChangeEventLog(reader, query) && GetLastError() == 5, 2);
    CHECK(!NotifyChangeEventLog(log, target) && GetLastError() == 6, 3);
    CHECK(!NotifyChangeEventLog(reader, log) && GetLastError() == 6, 4);
    CHECK(NotifyChangeEventLog(reader, target) && NotifyChangeEventLog(reader, target), 5);
    CHECK(CloseHandle(target), 6);
    // A pulse sent when no thread is waiting must leave no signal.
    CHECK(ReportEventW(log, 4, 0, 19, 0, 0, 0, 0, 0), 7);
    CHECK(WaitForSingleObject(query, 0) == 258 && DeregisterEventSource(log), 8);
    B data[Packet];
    for (D i = 0; i < Packet; i++) {
        CHECK(!SignalObjectAndWait(ready, query, 6000, 0), 9);
        CHECK(WaitForSingleObject(query, 0) == 258, 10);
        D n, need;
        CHECK(ReadEventLogW(reader, 6, i + 2, item.bytes, sizeof item, &n, &need), 11);
        Record *r = &item.record;
        CHECK(n == r->length && n >= 64 && r->number == i + 2 && r->id == 0x60000000u + i &&
                  r->rawSize == 1 && r->raw < n - 4 && r->raw < sizeof item,
              12);
        data[i] = item.bytes[r->raw];
    }
    D n;
    CHECK(GetNumberOfEventLogRecords(reader, &n) && n == 16, 13);
    CHECK(CloseEventLog(reader), 14);
    CHECK(!NotifyChangeEventLog(reader, ready) && GetLastError() == 6, 15);
    CHECK(CloseHandle(query), 16);
    CHECK(WriteFile(GetStdHandle(-11), data, Packet, &n, 0) && n == Packet, 17);
    signal(done);
    finish(ready, done);
}
