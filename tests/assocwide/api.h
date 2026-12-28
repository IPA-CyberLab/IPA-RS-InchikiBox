#include "../execwide/api.h"
API H FindExecutableW(const W *, const W *, W *);
API H FindExecutableA(const char *, const char *, char *);
API U GetFileAttributesW(const W *);
API int DeleteFileW(const W *);
API U GetFullPathNameW(const W *, U, W *, W **);
API U RegCreateKeyExW(H, const W *, U, W *, U, U, H, H *, U *);
API U RegSetValueExW(H, const W *, U, U, const void *, U);
API U RegOpenKeyExW(H, const W *, U, U, H *);
API U RegQueryValueExW(H, const W *, H, U *, void *, U *);
API U RegDeleteValueW(H, const W *);
API U RegCloseKey(H);
static inline int equal_a(const char *a, const char *b) {
    for (U i = 0; i < 260; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
