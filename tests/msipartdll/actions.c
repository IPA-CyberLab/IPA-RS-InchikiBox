// Exercise explicit component state independently of its feature.
// A failed selection must stop this synthetic installation.
typedef unsigned long D;
typedef unsigned short W;
#define API __declspec(dllimport)
API D MsiGetPropertyW(D, const W *, W *, D *);
API D MsiSetComponentStateW(D, const W *, int);
API D MsiSetComponentStateA(D, const char *, int);
API D MsiSetFeatureStateW(D, const W *, int);
API D MsiGetFeatureStateW(D, const W *, int *, int *);
API D MsiGetComponentStateW(D, const W *, int *, int *);
API D MsiEvaluateConditionW(D, const W *);
static volatile int ready;
int __stdcall DllMain(void *module, D reason, void *reserved) {
    (void)reserved;
    if (reason == 1)
        ready = module != 0;
    if (!reason)
        ready = 0;
    return ready || !reason;
}
static int selection(D h, int feature, int component) {
    int prior, action;
    if (MsiGetFeatureStateW(h, L"Extras", &prior, &action) || prior != 2 || action != feature)
        return 0;
    if (MsiGetComponentStateW(h, L"Addendum", &prior, &action) || prior != 2 || action != component)
        return 0;
    return MsiEvaluateConditionW(h, L"&Main=3 AND $Documents=3") == 1 &&
           MsiEvaluateConditionW(h, L"&Extras=3") == (feature == 3) &&
           MsiEvaluateConditionW(h, L"$Addendum=3") == (component == 3);
}
__declspec(dllexport) D __stdcall SelectNotes(D h) {
    W value[4];
    D n = 4;
    if (!ready || MsiGetPropertyW(h, L"PICK", value, &n) || n != 1 ||
        (value[0] != '0' && value[0] != '1') || !selection(h, -1, -1))
        return 1603;
    int include = value[0] == '1';
    if (include) {
        if (MsiSetComponentStateA(h, "Addendum", 3) || !selection(h, -1, 3))
            return 1603;
    } else if (MsiSetFeatureStateW(h, L"Extras", 3) || !selection(h, 3, 3) ||
               MsiSetComponentStateW(h, L"Addendum", 2) || !selection(h, 3, -1))
        return 1603;
    n = 4;
    if (MsiGetPropertyW(h, L"CANCEL", value, &n))
        return 1603;
    return n && value[0] == '1' ? 1602 : 0;
}
