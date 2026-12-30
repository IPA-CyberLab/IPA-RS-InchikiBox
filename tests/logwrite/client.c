#include "log.h"
void start(void) {
    H ready = rendezvous(L"ログ準備"), written = rendezvous(L"ログ発行");
    B bytes[Packet];
    for (D n = 0, step; n < Packet; n += step)
        CHECK(ReadFile(GetStdHandle(-10), bytes + n, Packet - n, &step, 0) && step, 1);
    await(ready);
    H wide = RegisterEventSourceW(0, L"東京");
    H ansi = RegisterEventSourceA(0, "Second");
    CHECK(wide && ansi, 2);
    CHECK(!CloseEventLog(wide) && GetLastError() == 6, 3);
    const W *first[] = {L"東京", L"", L"ABC"};
    CHECK(ReportEventW(wide, 4, 19, 0x400021ab, 0, 3, Packet, first, bytes), 4);
    const char *other[] = {TokyoA, "next"};
    CHECK(ReportEventA(ansi, 2, 3, 0x80000001u, 0, 2, 0, other, 0), 5);
    CHECK(ReportEventW(wide, 1, 0, 99, 0, 0, 0, 0, 0), 6);
    CHECK(DeregisterEventSource(wide) && DeregisterEventSource(ansi), 7);
    CHECK(!ReportEventW(wide, 4, 0, 1, 0, 0, 0, 0, 0) && GetLastError() == 6, 8);
    signal(written);
    await(ready);
    finish(ready, written);
}
