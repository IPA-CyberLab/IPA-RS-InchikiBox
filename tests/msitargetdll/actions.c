// Immediate action in our own synthetic package. The selector can only
// choose between two literals within the private guest volume.
typedef unsigned long D;
typedef unsigned short W;
#define API __declspec(dllimport)
API D MsiGetPropertyW(D, const W *, W *, D *);
API D MsiGetTargetPathW(D, const W *, W *, D *);
API D MsiSetTargetPathW(D, const W *, const W *);
API D MsiSetTargetPathA(D, const char *, const char *);
API D MsiSetFeatureStateW(D, const W *, int);
static volatile int attached;
int __stdcall DllMain(void *module, D reason, void *reserved) {
    (void)reserved;
    if (reason == 1)
        attached = module != 0;
    if (!reason)
        attached = 0;
    return attached || !reason;
}
__declspec(dllexport) D __stdcall SelectFolder(D h) {
    W value[64];
    D n = 64;
    if (!attached || MsiGetPropertyW(h, L"PICK", value, &n) || n != 1 ||
        (value[0] != '0' && value[0] != '1'))
        return 1603;
    int note = value[0] == '1';
    const W *path = note ? L"C:\\Inchiki\\表 ソ\\" : L"C:\\Inchiki\\Chosen\\";
    D status = note ? MsiSetTargetPathW(h, L"APPDIR", path)
                    : MsiSetTargetPathA(h, "APPDIR", "C:\\Inchiki\\Chosen\\");
    if (status)
        return status;
    n = 64;
    if (MsiGetTargetPathW(h, L"APPDIR", value, &n) || n >= 64)
        return 1603;
    for (D i = 0; i <= n; i++)
        if (value[i] != path[i] || (!value[i] && i != n))
            return 1603;
    if (note && MsiSetFeatureStateW(h, L"Extras", 3))
        return 1603;
    n = 64;
    if (MsiGetPropertyW(h, L"CANCEL", value, &n))
        return 1603;
    return n && value[0] == '1' ? 1602 : 0;
}
