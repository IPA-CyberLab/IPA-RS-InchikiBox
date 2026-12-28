#include "../classes/api.h"
API int GetBinaryTypeW(const W *, U *);
API int GetBinaryTypeA(const char *, U *);
API U GetModuleFileNameW(H, W *, U);
API U GetModuleFileNameA(H, char *, U);
API int DeleteFileW(const W *);
API H GetCurrentProcess(void);
API int GetProcessHandleCount(H, U *);
static inline void classify(const W *wide, const char *narrow) {
    U value = 0x51515151;
    OBS(!!GetBinaryTypeW(wide, &value));
    note(value);
    value = 0x51515151;
    OBS(!!GetBinaryTypeA(narrow, &value));
    note(value);
}
