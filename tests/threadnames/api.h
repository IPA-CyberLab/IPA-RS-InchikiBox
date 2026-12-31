typedef unsigned short W;
typedef unsigned long D;
typedef unsigned long long Q;
_Static_assert(sizeof(Q) == 8 && sizeof(W) == 2 && sizeof(D) == 4, "Win64 ABI");
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API int CloseHandle(Q);
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
API Q GetCurrentThread(void);
API Q GetCurrentProcess(void);
API D SetThreadDescription(Q, const W *);
API D GetThreadDescription(Q, W **);
API int DuplicateHandle(Q, Q, Q, Q *, D, int, D);
API void SetLastError(D);
API D GetLastError(void);
API Q LocalFree(void *);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D ResumeThread(Q);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
