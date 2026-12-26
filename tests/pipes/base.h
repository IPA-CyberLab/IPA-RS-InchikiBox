typedef unsigned int U;
typedef unsigned short W;
typedef void *H;
#define API __declspec(dllimport)
#define BAD ((H) - 1)
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API U GetCurrentProcessId(void);
API H CreateNamedPipeW(const W *, U, U, U, U, U, U, H);
API int ConnectNamedPipe(H, H);
API int DisconnectNamedPipe(H);
API int WaitNamedPipeW(const W *, U);
API int GetNamedPipeInfo(H, U *, U *, U *, U *);
API int SetNamedPipeHandleState(H, U *, U *, U *);
API int PeekNamedPipe(H, void *, U, U *, U *, U *);
API int GetNamedPipeServerProcessId(H, U *);
API int GetNamedPipeClientProcessId(H, U *);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int FlushFileBuffers(H);
API int CloseHandle(H);
API U GetFileType(H);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API H CreateThread(H, unsigned long long, U (*)(H), H, U, U *);
