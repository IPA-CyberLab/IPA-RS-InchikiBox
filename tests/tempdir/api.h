#include "../classes/api.h"
API U GetTempPathA(U, char *);
API U GetTempPathW(U, W *);
API U GetTempPath2A(U, char *);
API U GetTempPath2W(U, W *);
API U GetTempFileNameA(const char *, const char *, U, char *);
API U GetTempFileNameW(const W *, const W *, U, W *);
API int SetEnvironmentVariableW(const W *, const W *);
API U GetCurrentDirectoryW(U, W *);
API U GetFileAttributesW(const W *);
API int DeleteFileW(const W *);
API int DeleteFileA(const char *);
API H CreateFileA(const char *, U, U, H, U, U, H);
API int GetFileSizeEx(H, Word *);
static inline int temp_equal(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
