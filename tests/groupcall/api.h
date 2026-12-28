#include "../usercall/api.h"
// Both service probes use five phases. The service runner checks NetUser
// access before start and after stop. The controller also checks aliases.
#define TEAM L"班一"
#define CHANGED L"改名済"
#define GLOBAL L"Domain Users"
typedef struct {
    const W *name, *comment;
} Group1;
typedef struct {
    void *sid;
    D use;
    const W *name;
} Member2;
typedef unsigned long long Resume;
_Static_assert(sizeof(Group1) == 16 && sizeof(Member2) == 24, "local membership ABI");
API D NetLocalGroupAdd(const W *, D, const void *, D *);
API D NetLocalGroupSetInfo(const W *, const W *, D, const void *, D *);
API D NetLocalGroupDel(const W *, const W *);
API D NetLocalGroupGetInfo(const W *, const W *, D, void **);
API D NetLocalGroupAddMembers(const W *, const W *, D, const void *, D);
API D NetLocalGroupDelMembers(const W *, const W *, D, const void *, D);
API D NetLocalGroupGetMembers(const W *, const W *, D, void **, D, D *, D *, Resume *);
API D NetUserGetLocalGroups(const W *, const W *, D, D, void **, D, D *, D *);
API D NetGroupAddUser(const W *, const W *, const W *);
API D NetGroupDelUser(const W *, const W *, const W *);
static Group1 team = {TEAM, L"検査"};
static const W *both[] = {L".\\Guest", PERSON};
static void lookup(const W *key, D *sid, D type) {
    D n = 68, size = 32, use = 0;
    W prefix[32];
    CHECK(LookupAccountNameW(0, key, sid, &n, prefix, &size, &use) && use == type, 40);
}
