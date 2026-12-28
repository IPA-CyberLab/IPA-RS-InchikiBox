#include "../msipkg/output.h"
API D GetLastError(void);
API int CreateWellKnownSid(D, const void *, void *, D *);
API int EqualSid(const void *, const void *);
API int InitializeAcl(void *, D, D);
API int IsValidAcl(const void *);
API int GetAclInformation(const void *, void *, D, D);
API int GetAce(const void *, D, void **);
API int AddAccessAllowedAce(void *, D, D, const void *);
API int AddAccessDeniedAce(void *, D, D, const void *);
API int AddAccessAllowedAceEx(void *, D, D, D, const void *);
API int AddAccessDeniedAceEx(void *, D, D, D, const void *);
API int AddAce(void *, D, D, const void *, D);
API int DeleteAce(void *, D);
API int InitializeSecurityDescriptor(void *, D);
API int IsValidSecurityDescriptor(const void *);
API int GetSecurityDescriptorControl(const void *, W *, D *);
API int SetSecurityDescriptorControl(void *, W, W);
API int GetSecurityDescriptorDacl(const void *, D *, void **, D *);
API int SetSecurityDescriptorDacl(void *, D, void *, D);
API int GetSecurityDescriptorSacl(const void *, D *, void **, D *);
API int SetSecurityDescriptorSacl(void *, D, void *, D);
API int GetSecurityDescriptorOwner(const void *, void **, D *);
API int SetSecurityDescriptorOwner(void *, void *, D);
API int GetSecurityDescriptorGroup(const void *, void **, D *);
API int SetSecurityDescriptorGroup(void *, void *, D);
API D GetSecurityDescriptorLength(const void *);
API int MakeSelfRelativeSD(const void *, void *, D *);
API int MakeAbsoluteSD(const void *, void *, D *, void *, D *, void *, D *, void *, D *, void *,
                       D *);
typedef struct {
    B type, flags;
    W bytes;
    D mask;
    B sid[68];
} Entry;
typedef struct {
    D count, used, free;
} Sizes;
typedef struct {
    B rev, reserved;
    W control;
    D unused;
    void *owner, *group, *sacl, *dacl;
} Descriptor;
_Static_assert(sizeof(Descriptor) == 40, "Win64 absolute format");
static D acl[13], world[17], admins[17], packed[128];
static void damaged(void) {
    Sizes usage;
    D bad[12];
    CHECK(InitializeAcl(bad, sizeof bad, 2), 50);
    CHECK(AddAccessDeniedAceEx(bad, 2, 1, 3, admins), 51);
    CHECK(!AddAccessAllowedAce(bad, 2, 4, world) && GetLastError() == 1344, 52);
    CHECK(GetAclInformation(bad, &usage, 12, 2) && usage.count == 1 && usage.used == 32, 53);
    CHECK(!GetAce(bad, 1, (void **)&usage) && GetLastError() == 87, 54);
    CHECK(InitializeAcl(bad, sizeof bad, 2), 55);
    D both[10] = {0x00140000, 4, 0x101, 0x1000000, 0, 0x10000000, 5, 0, 0, 0};
    CHECK(!AddAce(bad, 2, 0, both, sizeof both) && GetLastError() == 1336, 56);
    CHECK(GetAclInformation(bad, &usage, 12, 2) && usage.count == 0 && usage.used == 8, 57);
    CHECK(AddAccessAllowedAce(bad, 2, 4, world), 58);
    bad[2] = 0x002c0000;
    CHECK(!IsValidAcl(bad), 59);
    bad[2] = 0x00140000;
    bad[4] = 0x1001;
    CHECK(!IsValidAcl(bad), 60);
    CHECK(!SetSecurityDescriptorOwner(packed, admins, 0) && GetLastError() == 1361, 61);
    D save = packed[4];
    packed[4] = 0xfffffffcu;
    CHECK(!IsValidSecurityDescriptor(packed), 62);
    packed[4] = 8;
    CHECK(!IsValidSecurityDescriptor(packed), 63);
    packed[4] = save;
    CHECK(IsValidSecurityDescriptor(packed), 64);
}
void start(void) {
    D n = 68, revision = 0, present = 0, def = 0;
    Descriptor sd;
    W control = 0;
    CHECK(CreateWellKnownSid(1, 0, world, &n) && n == 12, 1);
    n = 68;
    CHECK(CreateWellKnownSid(26, 0, admins, &n) && n == 16, 2);
    CHECK(InitializeAcl(acl, sizeof acl, 2) && IsValidAcl(acl), 3);
    CHECK(AddAccessDeniedAce(acl, 2, 2, admins), 4);
    CHECK(AddAccessAllowedAceEx(acl, 2, 3, 1, world), 5);
    Sizes usage;
    CHECK(GetAclInformation(acl, &usage, 12, 2) && usage.count == 2 && usage.used == 52 &&
              usage.free == 0,
          6);
    append("acl=");
    number(usage.count);
    append(",");
    number(usage.used);
    Entry *e = 0;
    CHECK(GetAce(acl, 0, (void **)&e) && e->type == 1 && e->bytes == 24 && EqualSid(e->sid, admins),
          7);
    D copy[6];
    for (D i = 0; i < 6; i++)
        copy[i] = ((D *)e)[i];
    CHECK(DeleteAce(acl, 0) && GetAce(acl, 0, (void **)&e) && e->type == 0 && e->flags == 3 &&
              e->mask == 1,
          8);
    CHECK(AddAce(acl, 2, 0, copy, sizeof copy) && IsValidAcl(acl), 9);
    CHECK(GetAce(acl, 0, (void **)&e) && e->mask == 2 && e->type == 1, 10);
    CHECK(InitializeSecurityDescriptor(&sd, 1), 11);
    void *p = 0;
    CHECK(GetSecurityDescriptorDacl(&sd, &present, &p, &def) && !present, 12);
    CHECK(SetSecurityDescriptorDacl(&sd, 1, 0, 1), 13);
    CHECK(GetSecurityDescriptorDacl(&sd, &present, &p, &def) && present && !p && def, 14);
    CHECK(SetSecurityDescriptorDacl(&sd, 1, acl, 0), 15);
    CHECK(SetSecurityDescriptorSacl(&sd, 0, 0, 0), 16);
    CHECK(GetSecurityDescriptorSacl(&sd, &present, &p, &def) && !present, 17);
    CHECK(SetSecurityDescriptorOwner(&sd, admins, 0) && SetSecurityDescriptorGroup(&sd, world, 1),
          18);
    CHECK(SetSecurityDescriptorControl(&sd, 0x1000, 0x1000), 19);
    CHECK(GetSecurityDescriptorControl(&sd, &control, &revision) && revision == 1 &&
              control == 0x1006,
          20);
    CHECK(IsValidSecurityDescriptor(&sd), 21);
    append(" flags=");
    number(control);
    n = 0;
    CHECK(!MakeSelfRelativeSD(&sd, 0, &n) && GetLastError() == 122 && n >= 100 &&
              n <= sizeof packed,
          22);
    CHECK(MakeSelfRelativeSD(&sd, packed, &n) && IsValidSecurityDescriptor(packed), 23);
    CHECK(GetSecurityDescriptorControl(packed, &control, &revision) && control == 0x9006, 24);
    CHECK(GetSecurityDescriptorLength(packed) == n, 25);
    append(" relative=");
    number(n);
    CHECK(GetSecurityDescriptorDacl(packed, &present, &p, &def) && present && !def && p != acl &&
              IsValidAcl(p),
          26);
    CHECK(GetSecurityDescriptorOwner(packed, &p, &def) && !def && p != admins &&
              EqualSid(p, admins),
          27);
    CHECK(GetSecurityDescriptorGroup(packed, &p, &def) && def && p != world && EqualSid(p, world),
          28);
    D header = 0, dacl = 0, sacl = 0, owner = 0, group = 0;
    CHECK(!MakeAbsoluteSD(packed, 0, &header, 0, &dacl, 0, &sacl, 0, &owner, 0, &group) &&
              GetLastError() == 122,
          29);
    CHECK(header == 40 && dacl == 52 && !sacl && owner == 16 && group == 12, 30);
    Descriptor again;
    D list[13], a[4], b[3];
    CHECK(MakeAbsoluteSD(packed, &again, &header, list, &dacl, 0, &sacl, a, &owner, b, &group), 31);
    CHECK(again.dacl == list && again.owner == a && again.group == b && !again.sacl &&
              again.control == 0x1006,
          32);
    CHECK(EqualSid(a, admins) && EqualSid(b, world) && IsValidAcl(list), 33);
    CHECK(GetAce(list, 1, (void **)&e) && e->type == 0 && EqualSid(e->sid, world), 34);
    append(" absolute=");
    number(header);
    if (private_profile())
        damaged();
    finish(0);
}
