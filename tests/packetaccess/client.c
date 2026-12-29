// Observe only caller-owned unnamed objects. For each request, print
// !create-status on failure, or granted-mask/bind-status/cancel-status.
// NtQueryObject is optional and its absence has a distinct marker.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API Q CreateIoCompletionPort(Q, Q, Q, D);
API Q CreateEventW(void *, int, int, const W *);
typedef D (*Create)(Q *, D, void *);
typedef D (*Associate)(Q, Q, Q, Q, Q, D, Q, B *);
typedef D (*Cancel)(Q, B);
typedef D (*Query)(Q, D, void *, D, D *);
static void hex(D n) {
    char buf[9];
    D i = 8;
    buf[i] = 0;
    do {
        buf[--i] = "0123456789abcdef"[n & 15];
        n >>= 4;
    } while (n);
    append(buf + i);
}
void start(void) {
    static const D masks[] = {0,          1,          2,          3,          0x1f0001,
                              0x1f0003,   0x10000000, 0x10000001, 0x20000000, 0x40000000,
                              0x80000000, 0x02000000, 0x100000,   0x001fffff, 0x10000040};
    Q nt = GetModuleHandleW(L"ntdll.dll");
    Create make = (Create)GetProcAddress(nt, "NtCreateWaitCompletionPacket");
    Associate link = (Associate)GetProcAddress(nt, "NtAssociateWaitCompletionPacket");
    Cancel cancel = (Cancel)GetProcAddress(nt, "NtCancelWaitCompletionPacket");
    Query query = (Query)GetProcAddress(nt, "NtQueryObject");
    CHECK(make && link && cancel, 1);
    Q port = CreateIoCompletionPort(~(Q)0, 0, 0, 1);
    Q event = CreateEventW(0, 0, 0, 0);
    CHECK(port && event, 2);
    append(query ? "query=1" : "query=0");
    for (D i = 0; i < sizeof(masks) / sizeof(masks[0]); i++) {
        Q handle = 0;
        D status = make(&handle, masks[i], 0);
        append(" ");
        if (status) {
            append("!");
            hex(status);
            continue;
        }
        CHECK(handle, 3);
        if (query) {
            D info[14], bytes;
            status = query(handle, 0, info, sizeof(info), &bytes);
            if (status)
                append("?");
            hex(status ? status : info[1]);
        } else {
            append("-");
        }
        append("/");
        hex(link(handle, port, event, 0, 0, 0, 0, 0));
        append("/");
        hex(cancel(handle, 1));
        CHECK(CloseHandle(handle), 4);
    }
    CHECK(CloseHandle(port) && CloseHandle(event), 5);
    finish(0);
}
