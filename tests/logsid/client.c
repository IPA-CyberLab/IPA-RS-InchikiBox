// Opaque test SID in an event. No token or identity lookup.
#include "../logwrite/log.h"
static B buf[512] __attribute__((aligned(8)));
static B sid[16] = {1, 2, 0, 0, 0, 0, 0, 42, 2, 0, 0, 0, 4, 3, 2, 1};
static B raw[5] = {0xff, 0, 0x80, 0, 1};
static D check(H h, int wide) {
    D n, need;
    int ok = wide ? ReadEventLogW(h, 6, 1, buf, sizeof buf, &n, &need)
                  : ReadEventLogA(h, 6, 1, buf, sizeof buf, &n, &need);
    CHECK(ok && n >= 80 && n <= sizeof buf, 10);
    Record *r = (Record *)buf;
    CHECK(r->length == n && r->number == 1 && r->sidSize == sizeof sid && !(r->sid & 3), 11);
    CHECK(r->sid >= 56 && r->sid < n - 16 && r->texts == r->sid + sizeof sid && r->count == 2, 12);
    for (D i = 0; i < sizeof sid; i++)
        CHECK(buf[r->sid + i] == sid[i], 13);
    CHECK(r->raw == r->texts + (wide ? 12 : 8) && r->rawSize == 5 && r->raw <= n - 9, 14);
    for (D i = 0; i < sizeof raw; i++)
        CHECK(buf[r->raw + i] == raw[i], 15);
    CHECK(*(D *)(buf + n - 4) == n, 16);
    return n;
}
void start(void) {
    H s = RegisterEventSourceW(0, L"日本語 Log");
    H h = OpenEventLogW(0, L"Application");
    CHECK(h && s, 1);
    sid[0] = 0;
    CHECK(!ReportEventW(s, 2, 0, 0, sid, 0, 0, 0, 0) && GetLastError() == 1337, 2);
    sid[0] = 1;
    sid[1] = 16;
    CHECK(!ReportEventW(s, 2, 0, 0, sid, 0, 0, 0, 0) && GetLastError() == 1337, 3);
    sid[1] = 2;
    const W *args[] = {L"東京", L"AB"};
    CHECK(ReportEventW(s, 4, 0, 91, sid, 2, sizeof raw, args, raw), 4);
    CHECK(DeregisterEventSource(s), 5);
    D wide = check(h, 1);
    CHECK(check(h, 0) < wide, 6);
    CHECK(CloseEventLog(h), 7);
    ExitProcess(0);
}
