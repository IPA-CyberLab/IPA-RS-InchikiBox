// Read a stream as soon as bytes arrive. The two writes deliberately span
// the historical 256-byte cutoff and two complete IPC buffers.
typedef unsigned U;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API U GetLastError(void);
API __declspec(noreturn) void ExitProcess(U);
static unsigned char data[8450];
void start(void) {
    H in = GetStdHandle(-10), out = GetStdHandle(-11);
    U size = 0, n = 123;
    if (!WriteFile(out, data, 0, &n, 0) || n)
        ExitProcess(1);
    while (size < sizeof data) {
        if (!ReadFile(in, data + size, sizeof data - size, &n, 0) || !n || n > sizeof data - size)
            ExitProcess(2);
        size += n;
    }
    U after = 0x12345678;
    int ok = ReadFile(in, &after, 4, &n, 0);
    if (n || after != 0x12345678 || (!ok && GetLastError() != 109))
        ExitProcess(3);
    if (!WriteFile(out, data, 257, &n, 0) || n != 257)
        ExitProcess(4);
    if (!WriteFile(out, data + 257, 8193, &n, 0) || n != 8193)
        ExitProcess(5);
    ExitProcess(0);
}
