// One local-only pipe per PE process. The server must create the first
// instance or abort. No filesystem, service, network peer or helper process.
#include "../qcpost/api.h"
API U GetCurrentProcessId(void);
API H CreateNamedPipeW(const unsigned short *, U, U, U, U, U, U, H);
API int ConnectNamedPipe(H, Overlap *);
API int DisconnectNamedPipe(H);
API int CancelIo(H);
API int CancelIoEx(H, Overlap *);
static unsigned short name[] = u"\\\\.\\pipe\\Inchiki非同期00000000";
static H peer, gate;
static inline H ev(void) {
    H h = CreateEventW(0, 1, 0, 0);
    CHECK(h, 21);
    return h;
}
static inline void start_server(int messages) {
    U pid = GetCurrentProcessId();
    for (U i = 0; i < 8; i++) {
        U digit = pid & 15;
        name[sizeof(name) / 2 - 2 - i] =
            (unsigned short)(digit < 10 ? '0' + digit : 'A' + digit - 10);
        pid >>= 4;
    }
    file = CreateNamedPipeW(name, 0x40080003u, messages ? 14 : 8, 1, 1024, 1024, 1200, 0);
    CHECK(file && file != (H)~0ull, 22);
    issuer = GetCurrentThreadId();
}
static inline void join_peer(int async) {
    peer = CreateFileW(name, 0xc0000000u, 0, 0, 3, async ? 0x40000080u : 128, 0);
    CHECK(peer && peer != (H)~0ull, 23);
}
static inline void start_pair(int messages) {
    start_server(messages);
    join_peer(0);
}
static inline void close_pair(void) {
    if (peer)
        drop(peer);
    drop(file);
    finish();
}
static inline void outcome(int ok) {
    U error = ok ? 0 : GetLastError();
    note(ok);
    note(error);
}
static inline void observe(Overlap *ov) {
    U n = 0x123456;
    SetLastError(0x7711);
    outcome(GetOverlappedResult(file, ov, &n, 0));
    note(n);
    report(ov);
}
static inline void inspect(H h, Overlap *ov, U ms, int alert) {
    U n = 0x3456;
    SetLastError(0x3344);
    outcome(GetOverlappedResultEx(h, ov, &n, ms, alert));
    note(n);
    report(ov);
}
static inline void pending(Overlap *ov, unsigned char *buffer, U n) {
    U count = 0xab;
    SetLastError(0x7799);
    int ok = ReadFile(file, buffer, n, &count, ov);
    U err = ok ? 0 : GetLastError();
    note(ok);
    note(err);
    note(count);
    report(ov);
    CHECK(!ok && err == 997, 24);
}
static inline void transmit(const char *p, U n) {
    U count = 0xaf;
    CHECK(WriteFile(peer, p, n, &count, 0) && count == n, 25);
}
static inline void ready(Overlap *ov) {
    note(WaitForSingleObject(ov->event ? ov->event : file, 1200));
    observe(ov);
}
static inline void listen(Overlap *ov) {
    SetLastError(0x2233);
    outcome(ConnectNamedPipe(file, ov));
    report(ov);
    note(WaitForSingleObject(ov->event, 0));
}
static inline void sent(void) {
    for (U k = 0; k < 5; k++)
        note(data[k]);
}
