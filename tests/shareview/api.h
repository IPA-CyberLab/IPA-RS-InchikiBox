#include "../services/winsvc.h"
#define SHARE L"Shared箱"
#define PATH L"C:\\Inchiki\\仕事"
typedef struct {
    const W *name;
    D kind;
    const W *comment;
    D permissions, limit, active;
    const W *path, *password;
    D reserved;
    void *security;
} Share;
_Static_assert(sizeof(Share) == 72 && __builtin_offsetof(Share, path) == 40, "SHARE_INFO_502");
API D NetShareAdd(const W *, D, Share *, D *);
API D NetShareGetInfo(const W *, const W *, D, Share **);
API D NetShareSetInfo(const W *, const W *, D, void *, D *);
API D NetShareDel(const W *, const W *, D);
API D NetApiBufferFree(void *);
static Share disk = {SHARE, 0, L"仕事用", 0, 0xffffffff, 0, PATH, 0, 0, 0};
static int equal(const W *a, const W *b) {
    for (D i = 0; i < 90; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
