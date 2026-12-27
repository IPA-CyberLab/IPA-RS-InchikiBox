#include "api.h"
static void receive(U n) {
    CHECK(GetQueuedCompletionStatus(port, &size, &key, &item, 3000), 51);
    CHECK(size == n && key == Key && item == &get && get.bytes == n && !get.status, 52);
}
void start(void) {
    setup();
    U stamp = 0, n = 0;
    while (n < sizeof stamp) {
        U bytes = 0;
        CHECK(
            ReadFile(GetStdHandle(-10), (unsigned char *)&stamp + n, sizeof stamp - n, &bytes, 0) &&
                bytes,
            53);
        n += bytes;
    }
    file = CreateNamedPipeW(channel, 0x40080003u, 14, 1, 128, 128, 500, 0);
    CHECK(file && file != (H)~0ull, 54);
    attach(file, Key);
    CHECK(!ConnectNamedPipe(file, &get) && GetLastError() == 997, 55);
    CHECK(SetEvent(opened_event), 56);
    receive(0);
    for (U serial = 0; serial < Exchanges; serial++) {
        CHECK(!WaitForSingleObject(reading_event, 3000), 57);
        CHECK(!ReadFile(file, &reply, sizeof reply, &n, &get) && GetLastError() == 997, 58);
        request = (Letter){stamp, serial, {0x65e5, 0x672c, 0x8a9e, 0}};
        send_message(&request);
        receive(sizeof reply);
        CHECK(reply.session == stamp && reply.serial == serial + 1 && reply.text[0] == 0x8a9e &&
                  reply.text[1] == 0x672c && reply.text[2] == 0x65e5 && !reply.text[3],
              59);
    }
    CHECK(WriteFile(GetStdHandle(-11), &reply.session, sizeof stamp, &n, 0) && n == sizeof stamp,
          60);
    CHECK(SetEvent(completed_event), 61);
    drop(port);
    cleanup();
}
