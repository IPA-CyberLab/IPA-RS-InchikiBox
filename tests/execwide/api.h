#include "../classes/api.h"
typedef struct {
    U size, mask;
    H owner;
    const void *verb, *file, *parameters, *directory;
    int show;
    H instance, idList, className, classes;
    U key;
    H icon, process;
} ExecuteInfo;
_Static_assert(sizeof(ExecuteInfo) == 112 && __builtin_offsetof(ExecuteInfo, instance) == 56 &&
                   __builtin_offsetof(ExecuteInfo, process) == 104,
               "SHELLEXECUTEINFO ABI");
API H ShellExecuteW(H, const W *, const W *, const W *, const W *, int);
API H ShellExecuteA(H, const char *, const char *, const char *, const char *, int);
API int ShellExecuteExW(ExecuteInfo *);
API int ShellExecuteExA(ExecuteInfo *);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U GetModuleFileNameW(H, W *, U);
API U GetModuleFileNameA(H, char *, U);
API U WaitForSingleObject(H, U);
API int GetExitCodeProcess(H, U *);
API W *GetCommandLineW(void);
API W **CommandLineToArgvW(const W *, int *);
API H LocalFree(H);
API U GetCurrentDirectoryW(U, W *);
API int CreateDirectoryW(const W *, H);
API int RemoveDirectoryW(const W *);
API int GetProcessHandleCount(H, U *);
API H GetCurrentProcess(void);
API U GetProcessId(H);
API U GetCurrentProcessId(void);
API int SetEnvironmentVariableW(const W *, const W *);
API U GetEnvironmentVariableW(const W *, W *, U);
