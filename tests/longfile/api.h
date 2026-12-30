// Only private scratch files, relative to the per-run work directory.
#include "../apcqueue/api.h"
typedef unsigned short W;
API H CreateFileW(const W *, U, U, H, U, U, H);
API int DeleteFileW(const W *);
API int CreateDirectoryW(const W *, H);
API int RemoveDirectoryW(const W *);
API U GetCurrentDirectoryW(U, W *);
API U GetCurrentDirectoryA(U, char *);
API int SetCurrentDirectoryW(const W *);
API int SetEnvironmentVariableW(const W *, const W *);
API U GetLongPathNameW(const W *, W *, U);
API U GetLongPathNameA(const char *, char *, U);
API int NeedCurrentDirectoryForExePathA(const char *);
API int NeedCurrentDirectoryForExePathW(const W *);
API int SetSearchPathMode(U);
API U SearchPathW(const W *, const W *, const W *, U, W *, W **);
API U SearchPathA(const char *, const char *, const char *, U, char *, char **);
static inline void create(const W *name) {
    H f = CreateFileW(name, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(f != (H)-1, 20);
    drop(f);
}
static inline int equal(const W *a, const W *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static inline int equal_a(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static const W key[] = L"NoDefaultCurrentDirectoryInExePath";
