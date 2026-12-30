// Each pair shares a private virtual disk and two auto-reset events.
// Multiple concurrent pairs deliberately use identical object names.
typedef unsigned short W;
typedef unsigned int D;
typedef unsigned char Byte;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
#define CHECK(test, code)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API H GetStdHandle(D);
API int WriteFile(H, const void *, D, D *, H);
API H CreateFileW(const W *, D, D, H, D, D, H);
API int ReadFile(H, void *, D, D *, H);
API int SetFilePointerEx(H, Q, Q *, D);
API int CloseHandle(H);
API D GetLastError(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API D WaitForSingleObject(H, D);
static const W path[] = L"Range.txt", moved[] = L"Renamed.txt";
static H a, b;
static void events(void) {
    a = CreateEventW(0, 0, 0, L"RangeReady");
    b = CreateEventW(0, 0, 0, L"RangeSeen");
    CHECK(a && b, 1);
}
static void wait_for(H event) {
    CHECK(!WaitForSingleObject(event, 4000), 2);
}
static void reject(H h, D pos, int write) {
    D data = 0x12345678, n = 77;
    CHECK(SetFilePointerEx(h, pos, 0, 0), 3);
    int ok = write ? WriteFile(h, &data, 4, &n, 0) : ReadFile(h, &data, 4, &n, 0);
    CHECK(!ok && GetLastError() == 33 && !n && data == 0x12345678, 4);
    Q at = 99;
    CHECK(SetFilePointerEx(h, 0, &at, 1) && at == pos, 5);
}
static void finish_pair(void) {
    CHECK(CloseHandle(a) && CloseHandle(b), 6);
    ExitProcess(0);
}
