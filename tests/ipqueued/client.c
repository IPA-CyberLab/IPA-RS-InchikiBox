// Hold both guest pool workers. Initial IP notifications still belong to
// the registering thread and can reenter registration synchronously.
#include "../ipnotify/api.h"
API int QueueUserWorkItem(D(__stdcall *)(Q), Q, D);
static Q arrived[2], done[2], release;
static volatile Q outer, inner_slot;
static D caller, seen, nested;
static volatile D completed[2];
static D __stdcall blocker(Q index) {
    CHECK(index < 2 && SetEvent(arrived[index]), 1);
    CHECK(!WaitForSingleObject(release, 5000), 2);
    completed[index] = 1;
    CHECK(SetEvent(done[index]), 3);
    return 0;
}
static void __stdcall inner(Q value, const void *row, D type) {
    CHECK(value == 0xc0123456789abcdeULL && !row && type == 3, 14);
    CHECK(GetCurrentThreadId() == caller && outer == 0x8877665544332211ULL, 15);
    CHECK(inner_slot == 0x7766554433221100ULL + nested, 19);
    ++inner_slot; // The second initial callback must see the first callback's write.
    nested++;
}
static void __stdcall probe(Q value, const void *row, D type) {
    CHECK(value == seen && !row && type == 3 && GetCurrentThreadId() == caller, 16);
    inner_slot = 0x7766554433221100ULL + nested;
    CHECK(!NotifyIpInterfaceChange(0, inner, 0xc0123456789abcdeULL, 1, (Q *)&inner_slot), 17);
    CHECK(nested == 2 * (seen + 1) && !CancelMibChangeNotify2(inner_slot), 18);
    seen++;
}
void start(void) {
    caller = GetCurrentThreadId();
    release = CreateEventW(0, 1, 0, 0);
    CHECK(release, 4);
    for (D i = 0; i < 2; i++) {
        arrived[i] = CreateEventW(0, 1, 0, 0);
        done[i] = CreateEventW(0, 1, 0, 0);
        CHECK(arrived[i] && done[i], 5);
        CHECK(QueueUserWorkItem(blocker, i, 0), 6);
        CHECK(!WaitForSingleObject(arrived[i], 4000), 7);
    }
    for (D i = 0; i < 80; i++) {
        outer = 0x8877665544332211ULL;
        CHECK(!NotifyUnicastIpAddressChange(i % 2 ? 2 : 23, probe, i, 1, (Q *)&outer) && outer, 8);
        CHECK(seen == i + 1 && !CancelMibChangeNotify2(outer), 9);
    }
    CHECK(!completed[0] && !completed[1] && SetEvent(release), 10);
    for (D i = 0; i < 2; i++) {
        CHECK(!WaitForSingleObject(done[i], 4000) && completed[i], 11);
        CHECK(CloseHandle(arrived[i]) && CloseHandle(done[i]), 12);
    }
    CHECK(CloseHandle(release), 13);
    number(completed[0] + completed[1]);
    append(",");
    number(seen);
    append(",");
    number(nested);
    finish(0);
}
