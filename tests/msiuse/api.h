// Only run against the session's private synthetic product catalog.
typedef unsigned D;
typedef unsigned short W;
typedef unsigned long long Q;
#define API __declspec(dllimport)
#define CHECK(test, code)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API int WriteFile(Q, const void *, D, D *, Q);
API D MsiEnumProductsW(D, W *);
API int MsiUseFeatureA(const char *, const char *);
API int MsiUseFeatureW(const W *, const W *);
API int MsiUseFeatureExA(const char *, const char *, D, D);
API int MsiUseFeatureExW(const W *, const W *, D, D);
API D MsiGetFeatureUsageA(const char *, const char *, D *, W *);
API D MsiGetFeatureUsageW(const W *, const W *, D *, W *);
static inline void narrow(char dest[39], const W *src) {
    for (D i = 0; i < 39; i++) {
        W c = src[i];
        dest[i] = c >= 'A' && c <= 'F' ? c + 32 : c;
    }
}
