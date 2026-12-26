// Compile the two roles separately. No CRT or system headers.
typedef unsigned long DWORD;
typedef void *HANDLE;
#define API __declspec(dllimport)
API HANDLE CreateFileW(const unsigned short *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
API HANDLE CreateEventW(void *, int, int, const unsigned short *);
API int SetEvent(HANDLE);
API int ResetEvent(HANDLE);
API DWORD WaitForSingleObject(HANDLE, DWORD);
API int CloseHandle(HANDLE);
API DWORD GetLastError(void);
API int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
API int ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
API __declspec(noreturn) void ExitProcess(DWORD);
#define REQUIRE(expr, step)                                                                        \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(step);                                                                     \
    } while (0)
#define INVALID ((HANDLE) - 1)
#define INPUT() CreateFileW(L"連絡.BIN", 0x80000000, 3, 0, 3, 128, 0)

void start(void) {
    HANDLE ready = CreateEventW(0, 0, 0, L"箱試験準備");
    HANDLE ack = CreateEventW(0, 0, 0, L"箱試験確認");
    HANDLE closed = CreateEventW(0, 1, 0, L"箱試験完了");
    REQUIRE(ready && ack && closed, 10);
    DWORD n = 0;
#ifdef WRITER
    HANDLE f = CreateFileW(L"連絡.bin", 0x40000000, 0, 0, 2, 128, 0);
    REQUIRE(f != INVALID, 11);
    REQUIRE(WriteFile(f, L"日本", 4, &n, 0) && n == 4, 12);
    REQUIRE(SetEvent(ready), 13);
    REQUIRE(WaitForSingleObject(ack, 3000) == 0, 14);
    REQUIRE(CloseHandle(f), 15);
    REQUIRE(SetEvent(closed), 16);
#else
    REQUIRE(WaitForSingleObject(ready, 3000) == 0, 21);
    REQUIRE(WaitForSingleObject(ready, 0) == 258, 22);
    REQUIRE(INPUT() == INVALID && GetLastError() == 32, 23);
    REQUIRE(SetEvent(ack), 24);
    REQUIRE(WaitForSingleObject(closed, 3000) == 0, 25);
    REQUIRE(WaitForSingleObject(closed, 0) == 0, 26);
    REQUIRE(ResetEvent(closed), 27);
    REQUIRE(WaitForSingleObject(closed, 2) == 258, 28);
    HANDLE f = INPUT();
    REQUIRE(f != INVALID, 29);
    DWORD word = 0;
    REQUIRE(ReadFile(f, &word, 4, &n, 0) && n == 4 && word == 0x672c65e5, 30);
    REQUIRE(CloseHandle(f), 31);
#endif
    REQUIRE(CloseHandle(ready) && CloseHandle(ack) && CloseHandle(closed), 32);
    ExitProcess(0);
}
