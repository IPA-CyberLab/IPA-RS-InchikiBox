// Separate the first anonymous pipe from a named server endpoint.
// The private test server rejects remote clients, never accepts data,
// and closes without opening the other end.
#include "../imgpath/api.h"
API int CreatePipe(H *, H *, H, U);
API H CreateNamedPipeW(const W *, U, U, U, U, U, U, H);
static U initial;
static void delta(void) {
    U n = handles();
    CHECK(n >= initial && n - initial < 32, 1);
    note(n - initial);
}
static void named(void) {
    W path[] = L"\\\\.\\pipe\\Inchiki-Order-00000000";
    U pid = GetCurrentProcessId();
    for (U i = 0; i < 8; i++) {
        path[COUNT(path) - i - 2] = L"0123456789ABCDEF"[pid & 15];
        pid >>= 4;
    }
    H server = CreateNamedPipeW(path, 0x80003, 8, 1, 64, 64, 0, 0);
    CHECK(server != (H)-1, 2);
    delta();
    CHECK(CloseHandle(server), 3);
    delta();
}
void start(void) {
    H read, write;
    initial = handles();
    named();
    CHECK(CreatePipe(&read, &write, 0, 0), 4);
    delta();
    named();
    CHECK(CloseHandle(write), 5);
    delta();
    CHECK(CloseHandle(read), 6);
    delta();
    named();
    done();
}
