#include "../linkfile/api.h"
typedef struct {
    U size, mask;
    H owner;
    const void *verb, *file, *parameters, *directory;
    int show;
    H instance, idList, className, classes;
    U key;
    H icon, process;
} Request;
typedef struct {
    U size;
    H reserved, desktop, title;
    U dimensions[7], flags;
    W show, count;
    H blob, stream[3];
} Startup;
_Static_assert(sizeof(Request) == 112 && __builtin_offsetof(Request, process) == 104, "execute");
_Static_assert(sizeof(Startup) == 104 && __builtin_offsetof(Startup, show) == 64, "startup");
API const W *GetCommandLineW(void);
API W **CommandLineToArgvW(const W *, int *);
API H LocalFree(H);
API U GetModuleFileNameW(H, W *, U);
API int ShellExecuteExW(Request *);
API int ShellExecuteExA(Request *);
API int GetProcessHandleCount(H, U *);
API H GetCurrentProcess(void);
API int GetExitCodeProcess(H, U *);
API U GetCurrentDirectoryW(U, W *);
API int CreateDirectoryW(const W *, H);
API void GetStartupInfoW(Startup *);
#define HOME L"C:\\Inchiki\\"
