// Separate executables. Only the writer sees standard input. Keep earlier
// streams open in the other process while the writer replaces the name.
#include "../filechange/api.h"
API Q GetStdHandle(D);
API Q CreateEventW(Q, int, int, const W *);
API D WaitForSingleObject(Q, D);
API int SetEvent(Q);
enum { Rounds = 8, Count = 3, Size = 16 };
#define HERE L"作業"
#define LATER L"完了"
#define NAME L"\\日報.txt"
static const W live[] = HERE NAME, draft[] = HERE L"\\下書き.tmp";
static Q ready, done;
static void setup(void) {
    ready = CreateEventW(0, 0, 0, L"置換準備");
    done = CreateEventW(0, 0, 0, L"置換応答");
    CHECK(ready && done, 61);
}
static void wait_for(Q event) {
    CHECK(!WaitForSingleObject(event, 5000), 62);
}
static void send(Q event) {
    CHECK(SetEvent(event), 63);
}
static void close_file(Q h) {
    CHECK(CloseHandle(h), 64);
}
static void receive(Q h, unsigned char *data) {
    D n = 0;
    for (D used = 0; used < Size; used += n)
        CHECK(ReadFile(h, data + used, Size - used, &n, 0) && n, 65);
}
static void finish(void) {
    close_file(ready);
    close_file(done);
    ExitProcess(0);
}
