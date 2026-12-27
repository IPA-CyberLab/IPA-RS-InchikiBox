#include "../classes/api.h"
API W **CommandLineToArgvW(const W *, int *);
API W *GetCommandLineW(void);
API U GetModuleFileNameW(H, W *, U);
API H LocalFree(H);
API Word LocalSize(H);
static inline U length16(const W *p) {
    U n = 0;
    while (n < 1024 && p[n])
        ++n;
    return n;
}
static inline int equal16(const W *a, const W *b) {
    for (U i = 0; i < 1024; ++i) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static inline W **split(const W *line, int *count) {
    W **v = CommandLineToArgvW(line, count);
    CHECK(v && *count > 0 && *count <= 80, 1);
    Word bytes = LocalSize(v);
    CHECK(bytes >= 8u * (U)*count, 2);
    for (int i = 0; i < *count; ++i) {
        Word offset = (Word)v[i] - (Word)v;
        CHECK(offset >= 8u * (U)*count && offset < bytes && !(offset & 1), 3);
        U size = length16(v[i]) + 1;
        CHECK(size <= 1024 && 2 * size <= bytes - offset, 4);
    }
    return v;
}
static inline void observe(const W *line) {
    // Only test literals use this helper. Do not serialize argv from Windows.
    int n = -1;
    W **v = split(line, &n);
    note(n);
    for (int i = 0; i < n; ++i) {
        U units = length16(v[i]);
        for (U j = 0; j <= units; ++j)
            note(v[i][j]);
    }
    CHECK(!LocalFree(v), 5);
}
