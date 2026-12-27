// A pair of local PEs for --session. The endpoints belong to different
// processes. A fresh broker is required for each invocation.
#include "../aqopen/api.h"
static const unsigned short channel[] = u"\\\\.\\pipe\\Inchiki相互応答";
static H opened_event, reading_event, completed_event, written_event;
static void setup(void) {
    opened_event = CreateEventW(0, 0, 0, u"Inchiki相互開始");
    reading_event = CreateEventW(0, 0, 0, u"Inchiki相互待機");
    completed_event = CreateEventW(0, 0, 0, u"Inchiki相互終了");
    written_event = ev();
    CHECK(opened_event && reading_event && completed_event, 41);
}
static void cleanup(void) {
    drop(written_event);
    drop(completed_event);
    drop(reading_event);
    drop(opened_event);
    drop(file);
    ExitProcess(0);
}
typedef struct {
    U session, serial;
    unsigned short text[4];
} Letter;
static Letter request, reply;
enum { Exchanges = 32 };
static void send_message(const Letter *letter) {
    // Suppress only the write packets. Replies must reach the port.
    put = (Overlap){.event = (H)((Q)written_event | 1)};
    U n;
    int ok = WriteFile(file, letter, sizeof *letter, &n, &put);
    CHECK(ok || GetLastError() == 997, 42);
    CHECK(WaitForSingleObject(written_event, 3000) == 0, 43);
    CHECK(GetOverlappedResult(file, &put, &n, 0) && n == sizeof *letter, 44);
}
