// Never export path bytes, lengths, the process ID or the host handle count.
#include "../classes/api.h"
API H GetCurrentProcess(void);
API U GetCurrentProcessId(void);
API U GetProcessVersion(U);
API U GetModuleFileNameW(H, W *, U);
API U GetModuleFileNameA(H, char *, U);
API int QueryFullProcessImageNameW(H, U, W *, U *);
API int QueryFullProcessImageNameA(H, U, char *, U *);
API U K32GetProcessImageFileNameW(H, W *, U);
API U K32GetProcessImageFileNameA(H, char *, U);
API U K32GetModuleFileNameExW(H, H, W *, U);
API U K32GetModuleFileNameExA(H, H, char *, U);
API int GetProcessHandleCount(H, U *);
static inline int same_text(const void *a, const void *b, U bytes) {
    const unsigned char *left = a, *right = b;
    for (U i = 0; i < bytes; ++i)
        if (left[i] != right[i])
            return 0;
    return 1;
}
static inline U handles(void) {
    U n;
    CHECK(GetProcessHandleCount(GetCurrentProcess(), &n), 40);
    return n;
}
