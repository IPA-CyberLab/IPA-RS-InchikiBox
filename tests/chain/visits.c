// Record the state after thread notifications, without assuming that
// Windows uses process dependency order for DLL_THREAD_ATTACH.
#define INITIAL 300
#define MARKS "hckl"
#include "../modules/common.h"
API D Advance(D);
API D OrdinalOnly(D);
API H CreateThread(H, unsigned long long, D (*)(H), H, D, D *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API H GetModuleHandleW(const unsigned short *);
API Proc GetProcAddress(H, const char *);
static Proc direct, inner;
static D child(H argument) {
    (void)argument;
    D start = OrdinalOnly(0);
    CHECK(value == 301 && start >= 200 && start < 210, 31);
    mark('0' + (start - 200));
    CHECK(inner(0) == 102 && Advance(5) == start * 1000 + 102, 32);
    CHECK(OrdinalOnly(0) == start + 5 && inner(0) == 107, 33);
    value = 0;
    return 0;
}
void start(void) {
    H h = GetModuleHandleW(L"relay.dll");
    H target = GetModuleHandleW(L"ibhelper.dll");
    CHECK(h && target && h != target && value == 301, 1);
    direct = GetProcAddress(h, "Advance");
    inner = GetProcAddress(target, "Advance");
    CHECK(direct && inner && direct != inner && GetProcAddress(h, "Forwarded") == inner &&
              GetProcAddress(h, "ByOrdinal") == inner,
          2);
    CHECK(Advance(1) == 202102 && inner(0) == 103 && OrdinalOnly(0) == 203, 3);
    mark('V');
    for (D i = 0; i < 2; i++) {
        H thread = CreateThread(0, 0, child, 0, 0, 0);
        CHECK(thread && !WaitForSingleObject(thread, 3000) && CloseHandle(thread), 4);
        CHECK(value == 301 && direct(0) == 203103 && OrdinalOnly(0) == 203, 5);
        mark('X' + i);
    }
    ExitProcess(0);
}
