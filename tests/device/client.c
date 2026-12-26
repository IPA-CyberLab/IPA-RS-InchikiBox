// Only used against the in-session device broker. Never run on Windows.
#include "protocol.h"
API H CreateFileW(const W *, U, U, H, U, U, H);
API int CloseHandle(H);
API U GetLastError(void);
API __declspec(noreturn) void ExitProcess(U);
API int ReadFile(H, H, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int DeviceIoControl(H, U, const void *, U, H, U, U *, H);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static const W path[] = L"\\\\.\\IBJournal";
static const W text[] = L"日本語の装置";
void start(void) {
    H missing = CreateFileW(L"\\\\.\\NoSuchDevice", 0x80000000, 0, 0, 3, 0, 0);
    CHECK(missing == (H)-1 && GetLastError() == 2, 1);
    H d = CreateFileW(path, 0xc0000000, 0, 0, 3, 0, 0);
    CHECK(d != (H)-1, 2);
    U n;
    CHECK(WriteFile(d, text, sizeof text, &n, 0) && n == sizeof text, 3);
    U stats[2] = {0};
    CHECK(!DeviceIoControl(d, Inspect, 0, 0, stats, 4, &n, 0) && GetLastError() == 122 && !n, 4);
    CHECK(DeviceIoControl(d, Inspect, 0, 0, stats, 8, &n, 0) && n == 8 && stats[0] == 1 &&
              stats[1] == sizeof text,
          5);
    CHECK(!DeviceIoControl(d, Inspect + 8, 0, 0, stats, 8, &n, 0) && GetLastError() == 1, 6);
    W replacement[2] = {L'東', L'京'};
    W returned[2];
    CHECK(DeviceIoControl(d, Exchange, replacement, 4, returned, 4, &n, 0) && n == 4, 7);
    CHECK(returned[0] == text[0] && returned[1] == text[1], 8);
    CHECK(CloseHandle(d), 9);
    d = CreateFileW(path, 0x80000000, 0, 0, 3, 0, 0);
    CHECK(d != (H)-1, 10);
    CHECK(!DeviceIoControl(d, Exchange, text, 4, returned, 4, &n, 0) && GetLastError() == 5, 11);
    CHECK(!WriteFile(d, text, 4, &n, 0) && GetLastError() == 5 && !n, 12);
    CHECK(DeviceIoControl(d, Inspect, 0, 0, stats, 8, &n, 0) && n == 8 && stats[0] == 2, 13);
    W out[24];
    CHECK(ReadFile(d, out, sizeof out, &n, 0) && n == sizeof text, 14);
    CHECK(out[0] == replacement[0] && out[1] == replacement[1], 15);
    for (U i = 2; i < sizeof text / 2; i++)
        CHECK(out[i] == text[i], 16);
    // Leave one handle open. The I/O manager must deliver cleanup and close.
    ExitProcess(0);
}
