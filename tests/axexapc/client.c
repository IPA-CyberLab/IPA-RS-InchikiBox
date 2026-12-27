#include "../anwait/api.h"
static Overlap third;
void start(void) {
    start_pair(0);
    CHECK(ReadFileEx(file, data, 1, &get, completed), 60);
    CHECK(ReadFileEx(file, data + 1, 1, &put, completed), 61);
    CHECK(ReadFileEx(file, data + 2, 1, &third, completed), 62);
    outcome(CancelIoEx(file, 0));
    drain(3);
    note(SleepEx(0, 1));
    close_pair();
}
