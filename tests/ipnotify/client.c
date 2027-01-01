// No enumeration, addresses, identifiers, payloads, or network operations.
// The initial confirmation has a NULL row. Ignore any later real changes.
#include "api.h"
static Q ready, context;
static D caller;
static volatile D seen, correct;
static void __stdcall notify(Q value, const void *row, D reason) {
    if (reason != 3)
        return;
    seen++;
    correct = (value == context) | ((D)!row << 1) | ((GetCurrentThreadId() != caller) << 2);
    CHECK(SetEvent(ready), 11);
}
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static void observe(Subscribe fn, D key) {
    const W families[3] = {0, 2, 23};
    for (D i = 0; i < 3; i++) {
        Q handle = 0;
        context = 0x4132567800000000ULL + key * 16 + i;
        ready = CreateEventW(0, 1, 0, 0);
        CHECK(ready, 1);
        seen = correct = 0;
        D status = fn(families[i], notify, context, 1, &handle);
        field(status);
        field(!!handle);
        if (!status) {
            CHECK(!WaitForSingleObject(ready, 4000), 2);
            CHECK(!CancelMibChangeNotify2(handle), 3);
        }
        field(seen);
        field(correct);
        CHECK(CloseHandle(ready), 4);
    }
    Q invalid = 0x1122334455667788ULL;
    D err = fn(0xffff, notify, 0, 0, &invalid);
    field(err);
    field(!invalid);
    if (!err)
        CHECK(!CancelMibChangeNotify2(invalid), 5);
}
void start(void) {
    caller = GetCurrentThreadId();
    observe(NotifyIpInterfaceChange, 1);
    observe(NotifyRouteChange2, 2);
    observe(NotifyUnicastIpAddressChange, 3);
    finish(0);
}
