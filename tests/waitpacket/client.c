// No external I/O. Wait on our own unnamed event and timer using a
// private completion port, checking payloads without printing pointers.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API Q CreateIoCompletionPort(Q, Q, Q, D);
API int GetQueuedCompletionStatus(Q, D *, Q *, Q *, D);
API Q CreateEventW(void *, int, int, const W *);
API int SetEvent(Q);
API int ResetEvent(Q);
API D WaitForSingleObject(Q, D);
API Q CreateWaitableTimerW(void *, int, const W *);
API int SetWaitableTimer(Q, const Q *, D, Q, Q, int);
API D GetLastError(void);
typedef D (*Create)(Q *, D, void *);
typedef D (*Associate)(Q, Q, Q, Q, Q, D, Q, B *);
typedef D (*Cancel)(Q, B);
static Create create_packet;
static Associate associate;
static Cancel cancel;
static Q port, packet;
static B marker;
static const Q key = 0x13572468abcdef01ull;
static D link(Q event, B *on) {
    return associate(packet, port, event, key, (Q)&marker, 0, 123, on);
}
static D pop(D ms) {
    Q k = 0, ctx = 77;
    D bytes;
    if (GetQueuedCompletionStatus(port, &bytes, &k, &ctx, ms)) {
        CHECK(k == key && ctx == (Q)&marker && bytes == 123, 10);
        return 1;
    }
    CHECK(!ctx && GetLastError() == 258, 11);
    return 0;
}
static void value(const char *label, D n) {
    append(label);
    number(n);
}
void start(void) {
    Q nt = GetModuleHandleW(L"ntdll.dll");
    create_packet = (Create)GetProcAddress(nt, "NtCreateWaitCompletionPacket");
    associate = (Associate)GetProcAddress(nt, "NtAssociateWaitCompletionPacket");
    cancel = (Cancel)GetProcAddress(nt, "NtCancelWaitCompletionPacket");
    CHECK(create_packet && associate && cancel, 1);
    port = CreateIoCompletionPort(~(Q)0, 0, 0, 1);
    Q event = CreateEventW(0, 0, 0, 0);
    Q timer = CreateWaitableTimerW(0, 0, 0);
    CHECK(port && event && timer, 2);
    D status = create_packet(&packet, 0x1f0001, 0);
    value("create=", status);
    if (status)
        status = create_packet(&packet, 1, 0);
    CHECK(!status && packet, 3);
    value(" idle=", cancel(packet, 1));
    B on = 99;
    CHECK(!link(event, &on) && !on && !pop(0), 4);
    value(" busy=", link(event, 0));
    CHECK(SetEvent(event) && pop(2000) && !pop(0), 5);
    value(" consumed=", WaitForSingleObject(event, 0));
    value(" done=", cancel(packet, 1));
    CHECK(ResetEvent(event) && !link(event, 0), 6);
    value(" cancel=", cancel(packet, 0));
    CHECK(SetEvent(event) && !pop(0), 7);
    CHECK(!link(event, &on) && on == 1, 8);
    value(" pending=", cancel(packet, 0));
    value(" remove=", cancel(packet, 1));
    value(" queued=", pop(0));
    Q due = (Q)-20000;
    CHECK(!link(timer, 0) && SetWaitableTimer(timer, &due, 0, 0, 0, 0), 9);
    CHECK(pop(2000) && !pop(0), 12);
    value(" timer=", WaitForSingleObject(timer, 0));
    CHECK(CloseHandle(packet) && CloseHandle(event) && CloseHandle(timer) && CloseHandle(port), 13);
    finish(0);
}
