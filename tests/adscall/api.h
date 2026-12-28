#include "../usercall/api.h"
typedef unsigned long long Q;
typedef struct {
    Q word[2];
} Id;
typedef struct {
    W type, x, y, z;
    W *text;
    Q extra;
} Result;
typedef struct {
    void *values, *names;
    D argc, named;
} Params;
typedef struct Ads Ads;
typedef struct {
    D (*query)(Ads *, const Id *, Ads **);
    D (*addref)(Ads *);
    D (*release)(Ads *);
    D (*count)(Ads *, D *);
    void *type;
    D (*ids)(Ads *, const Id *, const W **, D, D, D *);
    D (*invoke)(Ads *, D, const Id *, D, W, Params *, Result *, void *, D *);
    D (*name)(Ads *, W **);
    D (*class_name)(Ads *, W **);
    D (*guid)(Ads *, W **);
    D (*path)(Ads *, W **);
    D (*parent)(Ads *, W **);
    void *schema;
    D (*refresh)(Ads *);
    D (*update)(Ads *);
    D (*get)(Ads *, W *, Result *);
    void *put, *getex, *putex, *load;
    D (*description)(Ads *, W **);
    void *describe, *members;
    D (*member)(Ads *, W *, W *);
    D (*insert)(Ads *, W *);
    D (*erase)(Ads *, W *);
} Methods;
struct Ads {
    const Methods *m;
};
_Static_assert(sizeof(Result) == 24 && sizeof(Params) == 24 && sizeof(Methods) == 208,
               "IADsGroup ABI");
static const Id base = {{0x11cefd15fd8256d0ull, 0x53759e8c6002c4abull}},
                group = {{0x11cf410f27636b00ull, 0x53759e8c6002ffb1ull}}, zero_id = {{0, 0}};
#define TEAM L"試験組"
#define TARGET L"WinNT://./" TEAM L",group"
#define USERPATH L"WinNT://./" PERSON L",user"
#define ALT L"WinNT://./" ALIAS L",user"
API D NetLocalGroupAdd(const W *, D, const void *, D *);
API D NetLocalGroupDel(const W *, const W *);
API D CoInitializeEx(void *, D);
API void CoUninitialize(void);
API D ADsGetObject(const W *, const Id *, Ads **);
API W *SysAllocString(const W *);
API void SysFreeString(W *);
API D VariantClear(Result *);
API int GetComputerNameW(W *, D *);
static void text(W *got, const W *want) {
    CHECK(got && equal(got, want), 58);
    SysFreeString(got);
}
