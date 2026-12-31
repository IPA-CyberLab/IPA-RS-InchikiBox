#include "../cchfile/api.h"
API U PathCchCanonicalize(W *, Q, const W *);
API U PathCchCanonicalizeEx(W *, Q, const W *, U);
API U PathCchCombine(W *, Q, const W *, const W *);
API U PathCchCombineEx(W *, Q, const W *, const W *, U);
API U PathCchAppend(W *, Q, const W *);
API U PathCchAppendEx(W *, Q, const W *, U);
API U PathAllocCanonicalize(const W *, U, W **);
API U PathAllocCombine(const W *, const W *, U, W **);
API H LocalFree(H);
enum { Long = 1, Force = 2, Short = 4, Keep = 8, Extended = 16, Slash = 32 };
// Multiple short components. No access to the filesystem.
static W path[320] = L"C:\\";
static inline void fill(void) {
    for (U i = 3; i < 303; ++i)
        path[i] = i % 10 == 2 ? '\\' : 0x8868;
    path[303] = 'x';
}
