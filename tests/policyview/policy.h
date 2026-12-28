typedef struct {
    W bytes, maximum;
    D pad;
    const W *p;
} Unicode;
typedef struct {
    Q values[6];
} Attributes;
typedef struct {
    Unicode name;
    void *domain;
} Domain;
_Static_assert(sizeof(Unicode) == 16 && sizeof(Attributes) == 48 && sizeof(Domain) == 24,
               "Win64 LSA");
API D LsaOpenPolicy(const Unicode *, const Attributes *, D, Q *);
API D LsaClose(Q);
API D LsaFreeMemory(void *);
API D LsaNtStatusToWinError(D);
API D LsaEnumerateAccountsWithUserRight(Q, const Unicode *, void ***, D *);
API D LsaEnumerateAccountRights(Q, const void *, Unicode **, D *);
API D LsaAddAccountRights(Q, const void *, const Unicode *, D);
API D LsaRemoveAccountRights(Q, const void *, unsigned char, const Unicode *, D);
API D LsaQueryInformationPolicy(Q, D, Domain **);
API int CreateWellKnownSid(D, const void *, void *, D *);
API int EqualSid(const void *, const void *);
API int IsValidSid(const void *);
#define USTR(text)                                                                                 \
    { (W)(sizeof(text) - 2), (W)sizeof(text), 0, text }
static const Unicode login = USTR(L"SeInteractiveLogonRight"),
                     system_right = USTR(L"SeServiceLogonRight");
static const Attributes attributes = {0};
static void *guest_sid(Q h) {
    void **accounts = 0;
    D n = 0;
    CHECK(!LsaEnumerateAccountsWithUserRight(h, &login, &accounts, &n) && n == 1 &&
              IsValidSid(accounts[0]),
          51);
    Domain *domain = 0;
    CHECK(!LsaQueryInformationPolicy(h, 5, &domain) && domain->name.bytes > 0 &&
              IsValidSid(domain->domain),
          52);
    static D guest[17];
    D size = sizeof guest;
    CHECK(CreateWellKnownSid(39, domain->domain, guest, &size) && EqualSid(guest, accounts[0]), 53);
    CHECK(!LsaFreeMemory(domain) && !LsaFreeMemory(accounts), 54);
    return guest;
}
