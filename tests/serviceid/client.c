#include "../msipkg/output.h"
typedef struct {
    Q lo, hi;
} Guid;
typedef struct Unknown Unknown;
typedef struct {
    D (*query)(Unknown *, const Guid *, Unknown **);
    D (*add)(Unknown *);
    D (*release)(Unknown *);
    D (*service)(Unknown *, const Guid *, const Guid *, void **);
} Methods;
struct Unknown {
    const Methods *table;
    D refs;
};
API D IUnknown_QueryService(Unknown *, const Guid *, const Guid *, void **);
API Q GetModuleHandleW(const W *);
API Q LoadLibraryExW(const W *, Q, D);
API int FreeLibrary(Q);
API Q GetProcAddress(Q, const char *);
API D GetLastError(void);
static const Guid requested = {0x387383a585533339ULL, 0x82366183001ba237ULL};
static const Guid iid = {0x00d13532a55a3251ULL, 0x81deff0727113226ULL};
static Unknown root, provider;
static D mode, log;
static D add(Unknown *p) {
    CHECK(p == &provider, 1);
    return ++p->refs;
}
static D query(Unknown *p, const Guid *id, Unknown **result) {
    CHECK(p == &root && id->lo == 0x11ce74366d5140c1ULL && id->hi == 0xfa096000aa003480ULL, 2);
    log = log * 10 + 1;
    if (mode == 2) {
        *result = 0;
        return 0x80004002u;
    }
    *result = &provider;
    add(&provider);
    return 0;
}
static D release(Unknown *p) {
    CHECK(p == &provider && p->refs == 2, 3);
    log = log * 10 + 3;
    return --p->refs;
}
static D service(Unknown *p, const Guid *which, const Guid *id, void **result) {
    CHECK(p == &provider && p->refs == 2, 4);
    CHECK(which->lo == requested.lo && which->hi == requested.hi, 5);
    CHECK(id->lo == iid.lo && id->hi == iid.hi, 6);
    log = log * 10 + 2;
    *result = mode ? 0 : &root;
    if (!mode)
        ++root.refs;
    return mode ? 0x80040217u : 0;
}
static const Methods methods = {query, add, release, service};
// Match names only. Never invoke or dereference any of these addresses.
static const char *directory_export(void) {
    static const char *const names[] = {
        "ADsGetObject",        "ADsOpenObject",       "ADsBuildEnumerator", "ADsFreeEnumerator",
        "ADsEnumerateNext",    "ADsGetLastError",     "ADsSetLastError",    "ADsBuildVarArrayInt",
        "ADsBuildVarArrayStr", "ADsEncodeBinaryData", "AllocADsMem",        "AllocADsStr",
        "FreeADsMem",          "FreeADsStr",          "ReallocADsMem",      "ReallocADsStr"};
    Q h = LoadLibraryExW(L"activeds.dll", 0, 0x800);
    if (!h)
        return "absent";
    const char *match = "none";
    Q proc = GetProcAddress(h, (const char *)3);
    for (D i = 0; proc && i < sizeof(names) / sizeof(*names); i++)
        if (proc == GetProcAddress(h, names[i])) {
            match = names[i];
            break;
        }
    CHECK(FreeLibrary(h), 7);
    return match;
}
void start(void) {
    Q dll = GetModuleHandleW(L"shlwapi.dll");
    CHECK(dll && GetProcAddress(dll, "IUnknown_QueryService") &&
              GetProcAddress(dll, "IUnknown_QueryService") ==
                  GetProcAddress(dll, (const char *)176),
          8);
    root.table = provider.table = &methods;
    root.refs = provider.refs = 1;
    void *result = 0;
    CHECK(IUnknown_QueryService(&root, &requested, &iid, &result) == 0 && result == &root &&
              root.refs == 2 && provider.refs == 1 && log == 123,
          9);
    --root.refs;
    mode = 1;
    CHECK(IUnknown_QueryService(&root, &requested, &iid, &result) == 0x80040217u && !result &&
              provider.refs == 1 && log == 123123,
          10);
    mode = 2;
    D status = IUnknown_QueryService(&root, &requested, &iid, &result);
    CHECK((int)status < 0 && provider.refs == 1 && root.refs == 1 && log == 1231231, 11);
    if (private_profile()) {
        CHECK(!GetProcAddress(dll, (const char *)175) && GetLastError() == 127, 12);
        CHECK(!GetProcAddress(dll, (const char *)1) && GetLastError() == 127, 13);
    }
    append("log=");
    number(log);
    append(" miss=");
    number(status);
    append(" directory=");
    append(directory_export());
    finish(0);
}
