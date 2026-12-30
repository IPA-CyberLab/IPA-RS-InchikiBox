// Only against the accompanying interpreted device in a private session.
#include "shared.h"
typedef struct {
    U status;
    Q bytes;
} Io;
API H CreateFileW(const W *, U, U, H, U, U, H);
API int CloseHandle(H);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API int ResetEvent(H);
API U WaitForSingleObject(H, U);
API U GetLastError(void);
API void SetLastError(U);
API H GetCurrentProcess(void);
API U GetCurrentProcessId(void);
API int GetHandleInformation(H, U *);
API int SetHandleInformation(H, U, U);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API int FlushFileBuffers(H);
API __declspec(noreturn) void ExitProcess(U);
API int ReadFile(H, H, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int DeviceIoControl(H, U, const void *, U, H, U, U *, H);
API U NtDeviceIoControlFile(H, H, H, H, Io *, U, const void *, U, H, U);
API U NtReadFile(H, H, H, H, Io *, H, U, const Q *, U *);
API U NtWriteFile(H, H, H, H, Io *, const void *, U, const Q *, U *);
API U NtFlushBuffersFile(H, Io *);
API U NtClose(H);
#define CHECK(x, step)                                                                             \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(step);                                                                     \
    } while (0)
#define BAD ((H) - 1)
#define SENTINEL 0x1234abcdu
static const W path[] = L"\\\\.\\IBPage";
static ReportData report;
static Io io;
static B input[256], output[256];
static void prepare(void) {
    io.status = SENTINEL;
    io.bytes = SENTINEL;
    SetLastError(SENTINEL);
}
static void inspect(H h, U opens, U flush, Q pos, U access, U share) {
    prepare();
    CHECK(!NtDeviceIoControlFile(h, 0, 0, 0, &io, Report, 0, 0, &report, sizeof report), 10);
    CHECK(GetLastError() == SENTINEL && !io.status && io.bytes == sizeof report, 11);
    CHECK(report.opens == opens && report.flushes == flush, 12);
    CHECK(report.cleanups == opens - 1 && report.closes == opens - 1, 13);
    CHECK(report.position == pos && report.pid == GetCurrentProcessId(), 14);
    CHECK((report.access & 3) == access && report.share == share, 15);
    CHECK((report.options >> 24) == 1 && (report.options & 32), 16);
}
static void control(H h) {
    prepare();
    CHECK(NtDeviceIoControlFile(h, 0, 0, 0, &io, Report, 0, 0, &report, 4) == 0xc0000023, 20);
    CHECK(io.status == 0xc0000023 && !io.bytes && GetLastError() == SENTINEL, 21);
    CHECK(NtDeviceIoControlFile(h, 0, 0, 0, &io, Reject, 0, 0, 0, 0) == 0xe05700ab, 22);
    CHECK(io.status == 0xe05700ab && !io.bytes && GetLastError() == SENTINEL, 23);
    prepare();
    CHECK(NtDeviceIoControlFile(h, 0, 0, 0, &io, Report | 1, 0, 0, &report, sizeof report) ==
              0xc00000bb,
          24);
    CHECK(io.status == SENTINEL && io.bytes == SENTINEL, 25);
    CHECK(NtDeviceIoControlFile(h, h, 0, 0, &io, Report, 0, 0, &report, sizeof report) ==
              0xc0000008,
          26);
    CHECK(io.status == SENTINEL && io.bytes == SENTINEL, 27);
    for (U i = 0; i < sizeof input; i++)
        input[i] = (B)(i * 251);
    CHECK(!NtDeviceIoControlFile(h, 0, 0, 0, &io, Echo, input, sizeof input, output, sizeof output),
          28);
    CHECK(io.bytes == sizeof input && !io.status, 29);
    U n = 9;
    for (U i = 0; i < sizeof output; i++)
        CHECK(output[i] == (B)(input[i] ^ (3 * i + 1)), 30);
    CHECK(DeviceIoControl(h, Echo, output, sizeof output, output, sizeof output, &n, 0) &&
              n == sizeof output,
          31);
    for (U i = 0; i < n; i++)
        CHECK(output[i] == input[i], 32);
}
static void transfer(H h, H copy) {
    U n;
    CHECK(WriteFile(h, "abc", 3, &n, 0) && n == 3, 40);
    inspect(copy, 1, 0, 3, 3, 7);
    Q offset = 6;
    CHECK(!NtWriteFile(copy, 0, 0, 0, &io, "XYZ", 3, &offset, 0), 41);
    CHECK(!io.status && io.bytes == 3, 42);
    inspect(h, 1, 0, 9, 3, 7);
    CHECK(NtReadFile(copy, 0, 0, 0, &io, output, 1, 0, 0) == 0xc0000011, 43);
    CHECK(io.status == 0xc0000011 && !io.bytes, 44);
    offset = 1;
    CHECK(!NtReadFile(h, 0, 0, 0, &io, output, 5, &offset, 0) && io.bytes == 5, 45);
    CHECK(output[0] == 'b' && output[1] == 'c' && !output[2] && !output[3] && !output[4], 46);
    CHECK(ReadFile(copy, output, 9, &n, 0) && n == 3, 47);
    CHECK(output[0] == 'X' && output[1] == 'Y' && output[2] == 'Z', 48);
    offset = ~1ull;
    CHECK(!NtWriteFile(copy, 0, 0, 0, &io, "!", 1, &offset, 0) && io.bytes == 1, 49);
    offset = 0x100000001ull;
    CHECK(NtReadFile(h, 0, 0, 0, &io, output, 1, &offset, 0) == 0xc000000d, 50);
    CHECK(io.status == 0xc000000d && !io.bytes, 51);
    CHECK(!WriteFile(copy, input, Bytes, &n, 0) && GetLastError() == 112 && !n, 52);
    CHECK(FlushFileBuffers(h), 53);
    CHECK(!NtFlushBuffersFile(copy, &io) && !io.status && !io.bytes, 54);
    inspect(copy, 1, 2, 10, 3, 7);
}
// Keep the duplicate file position at 10 for the later reopen checks.
static void event_completion(H h, H alias) {
    H once = CreateEventW(0, 0, 0, 0), manual = CreateEventW(0, 1, 0, 0);
    H self = GetCurrentProcess(), limited = 0;
    CHECK(once && manual && DuplicateHandle(self, manual, self, &limited, 0x100000, 0, 0), 80);
    prepare();
    CHECK(!NtDeviceIoControlFile(h, manual, 0, 0, &io, Report, 0, 0, &report, sizeof report), 81);
    CHECK(!io.status && io.bytes == sizeof report && report.position == 10 &&
              GetLastError() == SENTINEL,
          82);
    CHECK(!WaitForSingleObject(limited, 0) && !WaitForSingleObject(manual, 0) && ResetEvent(manual),
          83);
    // Declined before dispatch. Neither IO_STATUS_BLOCK nor event changes.
    prepare();
    CHECK(NtDeviceIoControlFile(alias, limited, 0, 0, &io, Report, 0, 0, &report, sizeof report) ==
              0xc0000022,
          84);
    CHECK(io.status == SENTINEL && io.bytes == SENTINEL && WaitForSingleObject(manual, 0) == 258,
          85);
    CHECK(NtDeviceIoControlFile(h, manual, 0, 0, &io, Report | 1, 0, 0, &report, sizeof report) ==
              0xc00000bb,
          86);
    CHECK(io.status == SENTINEL && io.bytes == SENTINEL && WaitForSingleObject(manual, 0) == 258,
          87);
    CHECK(SetEvent(manual) &&
              NtDeviceIoControlFile(h, manual, 0, 0, &io, Report | 1, 0, 0, &report,
                                    sizeof report) == 0xc00000bb &&
              !WaitForSingleObject(manual, 0) && ResetEvent(manual),
          88);
    // Accepted and then completed with the device's private status.
    CHECK(NtDeviceIoControlFile(alias, once, 0, 0, &io, Reject, 0, 0, 0, 0) == 0xe05700ab, 89);
    CHECK(io.status == 0xe05700ab && !io.bytes && !WaitForSingleObject(once, 0) &&
              WaitForSingleObject(once, 0) == 258 && WaitForSingleObject(manual, 0) == 258,
          90);
    Q offset = 9;
    prepare();
    CHECK(!NtWriteFile(h, manual, 0, 0, &io, "?", 1, &offset, 0) && !io.status && io.bytes == 1 &&
              !WaitForSingleObject(limited, 0),
          91);
    CHECK(ResetEvent(manual), 92);
    B b = 0;
    CHECK(!NtReadFile(alias, once, 0, 0, &io, &b, 1, &offset, 0) && b == '?' && io.bytes == 1 &&
              !WaitForSingleObject(once, 0) && WaitForSingleObject(once, 0) == 258 &&
              WaitForSingleObject(limited, 0) == 258,
          93);
    // Preserve the earlier data across the following close and reopen.
    CHECK(!NtWriteFile(alias, once, 0, 0, &io, "!", 1, &offset, 0) && io.bytes == 1 &&
              !WaitForSingleObject(once, 0) && WaitForSingleObject(once, 0) == 258,
          97);
    offset = 0x100000001ull;
    CHECK(NtReadFile(h, manual, 0, 0, &io, &b, 1, &offset, 0) == 0xc000000d &&
              io.status == 0xc000000d && !io.bytes && !WaitForSingleObject(limited, 0),
          94);
    CHECK(CloseHandle(once) && CloseHandle(manual) && CloseHandle(limited), 95);
    prepare();
    CHECK(NtReadFile(alias, once, 0, 0, &io, &b, 1, &offset, 0) == 0xc0000008 &&
              io.status == SENTINEL && io.bytes == SENTINEL && GetLastError() == SENTINEL,
          96);
}
void start(void) {
    H h = CreateFileW(path, 0xc0000000, 7, 0, 3, 0, 0), other = 0, self = GetCurrentProcess();
    CHECK(h != BAD, 1);
    inspect(h, 1, 0, 0, 3, 7);
    CHECK(DuplicateHandle(self, h, self, &other, 0, 1, 2) && other != h, 2);
    U flags;
    CHECK(GetHandleInformation(other, &flags) && flags == 1, 3);
    CHECK(GetHandleInformation(h, &flags) && !flags, 4);
    CHECK(SetHandleInformation(other, 3, 2), 5);
    CHECK(!CloseHandle(other) && GetLastError() == 6, 6);
    CHECK(GetHandleInformation(other, &flags) && flags == 2, 7);
    control(h);
    transfer(h, other);
    event_completion(h, other);
    CHECK(!NtClose(h), 60);
    CHECK(!GetHandleInformation(h, &flags) && GetLastError() == 6, 61);
    CHECK(CreateFileW(path, 0x80000000, 7, 0, 3, 0, 0) == BAD && GetLastError() == 5, 62);
    inspect(other, 1, 2, 10, 3, 7);
    CHECK(SetHandleInformation(other, 2, 0) && CloseHandle(other), 63);
    H next = CreateFileW(path, 0x80000000, 1, 0, 3, 0, 0);
    CHECK(next != BAD && next != h && next != other, 64);
    inspect(next, 2, 2, 0, 1, 1);
    prepare();
    CHECK(NtDeviceIoControlFile(other, 0, 0, 0, &io, Report, 0, 0, &report, sizeof report) ==
              0xc0000008,
          65);
    CHECK(io.status == SENTINEL && io.bytes == SENTINEL, 66);
    CHECK(NtDeviceIoControlFile(next, 0, 0, 0, &io, Echo, input, 1, output, 1) == 0xc0000022, 67);
    CHECK(NtWriteFile(next, 0, 0, 0, &io, input, 2, 0, 0) == 0xc0000022, 68);
    CHECK(!FlushFileBuffers(next) && GetLastError() == 5, 69);
    U n;
    CHECK(ReadFile(next, output, 20, &n, 0) && n == 10 && output[0] == 'a' && output[9] == '!', 70);
    inspect(next, 2, 2, 10, 1, 1);
    // Leave two aliases, including a protected one. DriverUnload demands
    // exactly one cleanup and close for each successful create.
    CHECK(DuplicateHandle(self, next, self, &other, 0, 0, 2), 71);
    CHECK(SetHandleInformation(other, 2, 2), 72);
    ExitProcess(0);
}
