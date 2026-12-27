#include "../classes/api.h"
API U GetWindowsDirectoryW(W *, U);
API U GetWindowsDirectoryA(char *, U);
API U GetSystemWindowsDirectoryW(W *, U);
API U GetSystemWindowsDirectoryA(char *, U);
API U GetSystemDirectoryW(W *, U);
API U GetSystemDirectoryA(char *, U);
API U GetModuleFileNameW(H, W *, U);
API H LoadLibraryExW(const W *, H, U);
API int FreeLibrary(H);
API int SetEnvironmentVariableW(const W *, const W *);
API U GetEnvironmentVariableW(const W *, W *, U);
API int GetComputerNameW(W *, U *);
API int GetComputerNameA(char *, U *);
API int GetComputerNameExW(U, W *, U *);
API int GetComputerNameExA(U, char *, U *);
API int GetUserNameW(W *, U *);
API int GetUserNameA(char *, U *);
static inline U wlen(const W *text) {
    U n = 0;
    while (n < 512 && text[n])
        ++n;
    return n;
}
static inline U alen(const char *text) {
    U n = 0;
    while (n < 512 && text[n])
        ++n;
    return n;
}
static inline U fold(U c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static inline int same16(const W *x, const W *y) {
    for (U i = 0; i < 512; ++i) {
        if (fold(x[i]) != fold(y[i]))
            return 0;
        if (!x[i])
            return 1;
    }
    return 0;
}
