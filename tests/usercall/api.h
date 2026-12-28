#include "../services/winsvc.h"
enum { Phases = 5 };
#define PERSON L"User日本"
#define ALIAS L"改名後"
typedef struct {
    const W *name, *password;
    D age, priv;
    const W *home, *comment;
    D flags;
    const W *script;
} User1;
typedef struct {
    const W *name, *full, *comment;
    D flags;
    void *sid;
} User23;
_Static_assert(sizeof(User1) == 56 && sizeof(User23) == 40, "Net user structures");
API D NetUserAdd(const W *, D, const User1 *, D *);
API D NetUserGetInfo(const W *, const W *, D, void **);
API D NetUserSetInfo(const W *, const W *, D, const void *, D *);
API D NetUserDel(const W *, const W *);
API D NetApiBufferFree(void *);
API int LookupAccountNameW(const W *, const W *, void *, D *, W *, D *, D *);
API int LookupAccountSidW(const W *, const void *, W *, D *, W *, D *, D *);
API int EqualSid(const void *, const void *);
static User1 add = {PERSON, 0, 0, 1, 0, L"無効", 0x202, 0};
static void denied(void) {
    CHECK(NetUserAdd(0, 1, &add, 0) == 5 && NetUserDel(0, PERSON) == 5, 79);
}
static int equal(const W *a, const W *b) {
    for (D i = 0; i < 64; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
