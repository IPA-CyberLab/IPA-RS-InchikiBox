typedef unsigned long long Q;
typedef unsigned long D;
typedef unsigned short W;
#define API __declspec(dllimport)
API int WriteFile(Q, const void *, D, D *, void *);
API __declspec(noreturn) void ExitProcess(D);
#define CHECK(test, code)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
#include "../msipkg/report.h"
