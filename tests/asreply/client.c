#include "../asrequest/api.h"
static void arrived(U err, U bytes, Overlap *ov) {
    CHECK(!err && bytes == sizeof request && ov == &get && ov->bytes == bytes && !ov->status, 71);
    CHECK(GetCurrentThreadId() == issuer, 72);
    calls++;
}
void start(void) {
    setup();
    CHECK(!WaitForSingleObject(opened_event, 3000), 73);
    file = CreateFileW(channel, 0xc0000000u, 0, 0, 3, 0x40000080u, 0);
    CHECK(file && file != (H)~0ull, 74);
    issuer = GetCurrentThreadId();
    for (U serial = 0; serial < Exchanges; serial++) {
        CHECK(ReadFileEx(file, &request, sizeof request, &get, arrived), 75);
        CHECK(SetEvent(reading_event), 76);
        CHECK(SleepEx(3000, 1) == 192 && calls == serial + 1, 77);
        CHECK(request.serial == serial && request.text[0] == 0x65e5 && request.text[1] == 0x672c &&
                  request.text[2] == 0x8a9e && !request.text[3],
              78);
        reply = (Letter){request.session,
                         request.serial + 1,
                         {request.text[2], request.text[1], request.text[0], 0}};
        send_message(&reply);
    }
    CHECK(!WaitForSingleObject(completed_event, 3000), 79);
    cleanup();
}
