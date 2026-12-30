#include "../logwrite/log.h"
void start(void) {
    H ready = rendezvous(L"購読");
    H done = rendezvous(L"完了");
    H source = RegisterEventSourceW(0, L"更新");
    CHECK(source, 1);
    B data[Packet];
    for (D n = 0, step; n < Packet; n += step)
        CHECK(ReadFile(GetStdHandle(-10), data + n, Packet - n, &step, 0) && step, 2);
    for (D i = 0; i < Packet; i++) {
        await(ready);
        CHECK(ReportEventW(source, 4, 0, 0x60000000u + i, 0, 0, 1, 0, data + i), 3);
    }
    await(done);
    CHECK(DeregisterEventSource(source), 4);
    finish(ready, done);
}
