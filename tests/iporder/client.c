// No host addresses or handles are reported. Observe only the initial
// confirmation relative to the start and end of this call.
#include "../ipnotify/api.h"
static volatile Q handle;
static Q context;
static D caller;
static volatile D inside, count, mask;
static void __stdcall notice(Q value, const void *row, D type) {
    if (type != 3)
        return;
    mask &= (value == context) | ((D)!row << 1) | ((GetCurrentThreadId() == caller) << 2) |
            (inside << 3) | ((D)(handle == 0) << 4) | ((D)(handle == 0x1122334455667788ULL) << 5);
    ++count;
}
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static void observe(Subscribe fn, D key) {
    const W families[3] = {0, 2, 23};
    for (D i = 0; i < 3; ++i) {
        for (D initial = 0; initial <= 1; ++initial) {
            context = 0xabcdef0123450000ULL + key * 16 + i;
            count = 0;
            mask = 63;
            handle = 0x1122334455667788ULL;
            inside = 1;
            D status = fn(families[i], notice, context, (unsigned char)initial, (Q *)&handle);
            inside = 0;
            D observed = count;
            CHECK(!status && handle && handle != 0x1122334455667788ULL, 1);
            CHECK(!CancelMibChangeNotify2(handle), 2);
            field(observed);
            field(count);
            field(mask);
        }
    }
}
void start(void) {
    caller = GetCurrentThreadId();
    observe(NotifyIpInterfaceChange, 1);
    observe(NotifyRouteChange2, 2);
    observe(NotifyUnicastIpAddressChange, 3);
    finish(0);
}
