// Both peers check the identity reported independently by the kernel API.
#define LOCAL_PATH L"\\\\.\\pipe\\ProtectedPrefix\\Administrators\\" NAME L"\\ctrl"
#define BAD ((H)-1)
API H CreateNamedPipeW(const W *, D, D, D, D, D, D, H);
API int ConnectNamedPipe(H, H);
API int DisconnectNamedPipe(H);
API int GetNamedPipeClientProcessId(H, D *);
API int GetNamedPipeServerProcessId(H, D *);
API D GetCurrentProcessId(void);
API D GetFileType(H);
API H CreateFileW(const W *, D, D, H, D, D, H);
API int WaitNamedPipeW(const W *, D);
API int ReadFile(H, void *, D, D *, H);
#ifdef ASYNC_JOB
#include "../svcasync/overlap.h"
#else
static void send_bytes(H h, const void *p, D n) {
    D used;
    CHECK(WriteFile(h, p, n, &used, 0) && used == n, 48);
}
static void read_bytes(H h, void *p, D n) {
    for (D i = 0, used; i < n; i += used)
        CHECK(ReadFile(h, (unsigned char *)p + i, n - i, &used, 0) && used && used <= n - i, 49);
}
#ifdef LOCAL_JOB
static H endpoint;
static void listen_local(void) {
    CHECK(CreateNamedPipeW(L"\\\\.\\pipe\\Other", 3, 8, 1, 64, 64, 500, 0) == BAD &&
          GetLastError() == 5, 50);
    endpoint = CreateNamedPipeW(LOCAL_PATH, 0x80003, 8, 1, 64, 64, 500, 0);
    CHECK(endpoint != BAD && GetFileType(endpoint) == 3, 51);
    mark('L');
}
static void handle_local(void) {
    CHECK(ConnectNamedPipe(endpoint, 0) || GetLastError() == 535, 52);
    D client = 0;
    CHECK(GetNamedPipeClientProcessId(endpoint, &client) && client &&
          client != GetCurrentProcessId(), 53);
    unsigned char bytes[16], ack = 0;
    read_bytes(endpoint, bytes, sizeof bytes);
    for (D i = 0; i < 8; ++i) {
        unsigned char last = bytes[15 - i];
        bytes[15 - i] = bytes[i];
        bytes[i] = last;
    }
    send_bytes(endpoint, &client, 4);
    send_bytes(endpoint, bytes, sizeof bytes);
    read_bytes(endpoint, &ack, 1);
    CHECK(ack == 0x37 && DisconnectNamedPipe(endpoint) && CloseHandle(endpoint), 54);
}
#endif
#endif
