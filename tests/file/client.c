// A single relative name in a disposable working directory.
typedef unsigned long DWORD;
typedef void *HANDLE;
__declspec(dllimport) HANDLE CreateFileW(const unsigned short *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
__declspec(dllimport) int CloseHandle(HANDLE);
__declspec(dllimport) DWORD GetLastError(void);
__declspec(dllimport) int ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
__declspec(dllimport) int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
__declspec(dllimport) __declspec(noreturn) void ExitProcess(DWORD);
#define INVALID ((HANDLE)-1)
#define READ 0x80000000ul
#define WRITE 0x40000000ul
#define OPEN(access,share,mode) CreateFileW(L"data.bin",access,share,0,mode,128,0)

void start(void) {
    DWORD written, read, payload = 0x150c1213, copy = 0;
    HANDLE writer = OPEN(WRITE, 0, 2);
    if (writer == INVALID) ExitProcess(1);
    if (!WriteFile(writer, &payload, 4, &written, 0) || written != 4) ExitProcess(2);
    if (OPEN(READ, 3, 3) != INVALID || GetLastError() != 32) ExitProcess(3);
    if (!CloseHandle(writer)) ExitProcess(4);
    HANDLE reader = OPEN(READ, 1, 3);
    if (reader == INVALID) ExitProcess(5);
    if (OPEN(READ, 0, 3) != INVALID || GetLastError() != 32) ExitProcess(6);
    if (!ReadFile(reader, &copy, 4, &read, 0) || read != 4 || copy != payload)
        ExitProcess(7);
    if (!ReadFile(reader, &copy, 4, &read, 0) || read != 0) ExitProcess(8);
    if (!CloseHandle(reader)) ExitProcess(9);
    ExitProcess(0);
}
