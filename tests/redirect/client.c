// A generic byte forwarder. Only the selected child interprets the input.
#include "../pipes/base.h"
typedef struct {
    U size;
    H descriptor;
    int inherit;
} Security;
typedef struct {
    U size;
    unsigned char reserved[56];
    U flags;
    unsigned char rest[16];
    H input, output, error;
} Startup;
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
_Static_assert(sizeof(Security) == 24 && sizeof(Startup) == 104, "Windows 64-bit ABI");
API H GetStdHandle(U);
API H GetCurrentProcess(void);
API int CreatePipe(H *, H *, Security *, U);
API int GetHandleInformation(H, U *);
API int SetHandleInformation(H, U, U);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API int GetExitCodeProcess(H, U *);
static W line[] = L"sum.exe";
static void forward(H input, H output) {
    unsigned char buffer[7];
    for (;;) {
        U n = 0;
        if (!ReadFile(input, buffer, sizeof buffer, &n, 0)) {
            CHECK(GetLastError() == 109 && n == 0, 252);
            return;
        }
        if (!n)
            return;
        U done = 0;
        while (done < n) {
            U written;
            CHECK(WriteFile(output, buffer + done, n - done, &written, 0) && written &&
                      written <= n - done,
                  253);
            done += written;
        }
    }
}
void start(void) {
    Security sa = {sizeof sa, 0, 1};
    Startup s = {sizeof s};
    s.flags = 0x100;
    H writer, reader;
    CHECK(CreatePipe(&s.input, &writer, &sa, 0), 1);
    CHECK(CreatePipe(&reader, &s.output, &sa, 0), 2);
    U flags = 0;
    CHECK(GetHandleInformation(writer, &flags) && (flags & 1), 3);
    CHECK(SetHandleInformation(writer, 1, 0) && SetHandleInformation(reader, 1, 0), 4);
    CHECK(GetHandleInformation(writer, &flags) && !(flags & 1), 5);
    H me = GetCurrentProcess();
    CHECK(DuplicateHandle(me, s.output, me, &s.error, 0, 1, 2), 6);
    CHECK(s.error != s.output && GetHandleInformation(s.error, &flags) && (flags & 1), 7);
    Child child;
    CHECK(CreateProcessW(L"sum.exe", line, 0, 0, 1, 0, 0, 0, &s, &child), 8);
    CHECK(CloseHandle(s.input) && CloseHandle(s.output) && CloseHandle(s.error), 9);
    forward(GetStdHandle(-10), writer);
    CHECK(CloseHandle(writer), 10);
    forward(reader, GetStdHandle(-11));
    CHECK(CloseHandle(reader) && !WaitForSingleObject(child.process, 4000), 11);
    U result;
    CHECK(GetExitCodeProcess(child.process, &result) && CloseHandle(child.thread) &&
              CloseHandle(child.process),
          12);
    ExitProcess(result);
}
