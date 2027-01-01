// Run only on our isolated, fixed-topology station. Test actual callback
// lifetime, cancellation from another guest thread and the pool limit.
#include "../ipnotify/api.h"
API Q CreateThread(Q, Q, D(__stdcall *)(Q), Q, D, D *);
static Q entered, release, joining, prior;
static volatile Q watch;
static volatile D finished, cancelled, unexpected, returned;
static void __stdcall quiet(Q value, const void *row, D reason) {
    (void)value;
    (void)row;
    (void)reason;
    unexpected++;
}
static void __stdcall hold(Q value, const void *row, D reason) {
    CHECK(value == 0x9876543212345678ULL && !row && reason == 3, 25);
    CHECK(!returned && watch == prior, 32);
    CHECK(SetEvent(entered), 26);
    CHECK(!WaitForSingleObject(release, 4000), 27);
    CHECK(cancelled && watch == prior, 34);
    finished = 1;
}
static D __stdcall subscribe(Q arg) {
    CHECK(!NotifyRouteChange2(2, hold, arg, 1, (Q *)&watch), 30);
    CHECK(finished && watch && watch != prior, 31);
    returned = 1;
    return 0;
}
static D __stdcall cancel(Q v) {
    CHECK(v == watch && SetEvent(joining), 28);
    CHECK(!CancelMibChangeNotify2(v) && !finished && !returned, 29);
    cancelled = 1;
    return 0;
}
void start(void) {
    entered = CreateEventW(0, 1, 0, 0);
    joining = CreateEventW(0, 1, 0, 0);
    release = CreateEventW(0, 1, 0, 0);
    CHECK(entered && joining && release, 1);
    // A second thread can still use the old handle during confirmation.
    CHECK(!NotifyIpInterfaceChange(2, quiet, 0, 0, &prior) && prior, 35);
    watch = prior;
    Q caller = CreateThread(0, 0, subscribe, 0x9876543212345678ULL, 0, 0);
    CHECK(caller, 2);
    CHECK(!WaitForSingleObject(entered, 4000), 3);
    Q helper = CreateThread(0, 0, cancel, watch, 0, 0);
    CHECK(helper && !WaitForSingleObject(joining, 4000), 4);
    CHECK(!WaitForSingleObject(helper, 4000) && cancelled && watch == prior, 5);
    CHECK(CancelMibChangeNotify2(prior) == 87 && SetEvent(release), 6);
    CHECK(!WaitForSingleObject(caller, 4000) && returned && CloseHandle(caller), 33);
    CHECK(CloseHandle(helper) && CloseHandle(release) && CloseHandle(entered) &&
              CloseHandle(joining),
          7);
    CHECK(!CancelMibChangeNotify2(watch) && CancelMibChangeNotify2(watch) == 87, 8);
    Q slots[16], extra = 123;
    for (D i = 0; i < 16; i++) {
        CHECK(!NotifyUnicastIpAddressChange(23, quiet, i, 0, &slots[i]) && slots[i], 9);
        for (D j = 0; j < i; ++j)
            CHECK(slots[i] != slots[j], 10);
    }
    CHECK(NotifyIpInterfaceChange(2, quiet, 0, 1, &extra) == 8 && !extra, 11);
    CHECK(!CancelMibChangeNotify2(slots[0]), 12);
    CHECK(!NotifyIpInterfaceChange(2, quiet, 0, 0, &extra) && extra && extra != slots[0], 13);
    CHECK(CancelMibChangeNotify2(slots[0]) == 87 && !CancelMibChangeNotify2(extra), 14);
    for (D i = 1; i < 16; i++)
        CHECK(!CancelMibChangeNotify2(slots[i]), 15);
    CHECK(!unexpected, 16);
    number(cancelled);
    append(",");
    number(unexpected);
    finish(0);
}
