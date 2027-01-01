// Local fixed topology only. Keep both guest pool workers occupied while
// removing notifications that are queued behind them.
#include "../ipnotify/api.h"
static Q arrived[2], release;
static volatile D completed[2], unexpected;
static void __stdcall blocker(Q index, const void *row, D type) {
    CHECK(index < 2 && !row && type == 3, 1);
    CHECK(SetEvent(arrived[index]), 2);
    CHECK(!WaitForSingleObject(release, 5000), 3);
    completed[index] = 1;
}
static void __stdcall probe(Q value, const void *row, D type) {
    (void)value;
    (void)row;
    (void)type;
    unexpected++;
}
void start(void) {
    Q handles[2];
    release = CreateEventW(0, 1, 0, 0);
    CHECK(release, 4);
    for (D i = 0; i < 2; i++) {
        arrived[i] = CreateEventW(0, 1, 0, 0);
        CHECK(arrived[i], 5);
        CHECK(!NotifyIpInterfaceChange(0, blocker, i, 1, handles + i), 6);
        CHECK(!WaitForSingleObject(arrived[i], 4000), 7);
    }
    for (D i = 0; i < 80; i++) {
        Q pending = 0;
        CHECK(!NotifyUnicastIpAddressChange(i % 2 ? 2 : 23, probe, i, 1, &pending) && pending, 8);
        CHECK(!CancelMibChangeNotify2(pending), 9);
    }
    CHECK(!unexpected && !completed[0] && !completed[1] && SetEvent(release), 10);
    for (D i = 0; i < 2; i++) {
        CHECK(!CancelMibChangeNotify2(handles[i]) && completed[i], 11);
        CHECK(CloseHandle(arrived[i]), 12);
    }
    CHECK(CloseHandle(release) && !unexpected, 13);
    number(completed[0] + completed[1]);
    append(",");
    number(unexpected);
    finish(0);
}
