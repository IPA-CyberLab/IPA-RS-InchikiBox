#include "../msipkg/output.h"
API D NetApiBufferAllocate(D, void **);
API D NetApiBufferSize(void *, D *);
API D NetApiBufferReallocate(void *, D, void **);
API D NetApiBufferFree(void *);
API D NetUserGetInfo(const W *, const W *, D, void **);
API D NetLocalGroupGetInfo(const W *, const W *, D, void **);
API D NetUserGetLocalGroups(const W *, const W *, D, D, void **, D, D *, D *);
API D NetUserGetGroups(const W *, const W *, D, void **, D, D *, D *);
API D NetLocalGroupGetMembers(const W *, const W *, D, void **, D, D *, D *, Q *);
API int CheckTokenMembership(Q, const void *, D *);
API int IsWellKnownSid(const void *, D);
API int EqualSid(const void *, const void *);
API int OpenProcessToken(Q, D, Q *);
API int GetTokenInformation(Q, D, void *, D, D *);
API Q LocalAlloc(D, Q);
API Q LocalFree(Q);
typedef struct {
    W *name, *full, *comment;
    D flags;
    void *sid;
} User;
typedef struct {
    void *sid;
    D use;
    W *qualified;
} Member;
_Static_assert(sizeof(User) == 40 && sizeof(Member) == 24, "Win64 NetAPI");
static void private_checks(void) {
    void *p = 0;
    Q other = LocalAlloc(0, 20);
    D size;
    CHECK(other && NetApiBufferFree((void *)other) == 87 && !LocalFree(other), 10);
    CHECK(!NetApiBufferAllocate(16, &p), 11);
    CHECK(NetApiBufferSize((B *)p + 1, &size) == 87 && !NetApiBufferFree(p) &&
              NetApiBufferFree(p) == 87,
          12);
    CHECK(NetUserGetInfo(L"outside", L"Guest", 23, &p) == 50, 13);
    CHECK(NetUserGetInfo(0, L"unknown", 23, &p) == 2221, 14);
    CHECK(NetUserGetInfo(0, L"guest", 99, &p) == 124, 15);
    CHECK(!NetUserGetInfo(0, L"guest", 23, &p), 16);
    User *user = p;
    CHECK(same(user->name, L"Guest") && user->flags == 0x200 && IsWellKnownSid(user->sid, 39), 17);
    Q tok = 0, buf[24];
    CHECK(OpenProcessToken(~(Q)0, 8, &tok) && GetTokenInformation(tok, 1, buf, sizeof buf, &size) &&
              EqualSid(user->sid, (void *)buf[0]),
          18);
    CHECK(GetTokenInformation(tok, 5, buf, sizeof buf, &size) && IsWellKnownSid((void *)buf[0], 28),
          19);
    D yes = 0;
    CHECK(CheckTokenMembership(0, (void *)buf[0], &yes) && yes && CloseHandle(tok), 20);
    D count = 99, total = 99;
    CHECK(NetUserGetLocalGroups(0, L"Guest", 0, 0, &p, 1, &count, &total) == 234 && count == 0 &&
              total == 1 && !p,
          21);
    CHECK(!NetUserGetLocalGroups(0, L".\\Guest", 0, 1, &p, ~0u, &count, &total) && count == 1 &&
              total == 1 && same(*(W **)p, L"Guests"),
          22);
    CHECK(!NetApiBufferFree(p), 23);
    CHECK(!NetUserGetGroups(0, L"Guest", 0, &p, ~0u, &count, &total) && !count && !total && !p, 24);
    CHECK(NetLocalGroupGetInfo(0, L"Missing", 1, &p) == 2220, 25);
    CHECK(!NetLocalGroupGetInfo(0, L"BUILTIN\\Guests", 1, &p) && same(*(W **)p, L"Guests") &&
              !NetApiBufferFree(p),
          26);
    Q resume = 0;
    CHECK(!NetLocalGroupGetMembers(0, L"Guests", 2, &p, ~0u, &count, &total, &resume) &&
              count == 1 && total == 1 && !resume,
          27);
    Member *member = p;
    CHECK(EqualSid(user->sid, member->sid) && member->use == 1, 28);
    D i = 0;
    while (member->qualified[i] && member->qualified[i] != L'\\')
        i++;
    CHECK(i > 0 && same(member->qualified + i, L"\\Guest"), 29);
    CHECK(!NetApiBufferFree(p) && !NetApiBufferFree(user), 30);
    CHECK(!NetLocalGroupGetMembers(0, L"Administrators", 0, &p, ~0u, &count, &total, &resume) &&
              !p && !count && !total,
          31);
}
void start(void) {
    // No account or server queries run in the Windows reference profile.
    void *p = 0, *moved = 0, *barrier = 0;
    D size = 0;
    CHECK(!NetApiBufferAllocate(64, &p) && p, 1);
    CHECK(!NetApiBufferSize(p, &size) && size >= 64, 2);
    CHECK(!NetApiBufferAllocate(32, &barrier) && barrier && barrier != p, 3);
    for (D i = 0; i < 64; i++)
        ((B *)p)[i] = (B)(i * 7 + 11);
    CHECK(!NetApiBufferReallocate(p, 160, &moved) && moved, 4);
    CHECK(!NetApiBufferSize(moved, &size) && size >= 160, 5);
    D sum = 0;
    for (D i = 0; i < 64; i++) {
        CHECK(((B *)moved)[i] == (B)(i * 7 + 11), 6);
        sum += ((B *)moved)[i];
    }
    CHECK(!NetApiBufferFree(moved) && !NetApiBufferFree(barrier), 7);
    if (private_profile())
        private_checks();
    append("preserved=64 sum=");
    number(sum);
    finish(0);
}
