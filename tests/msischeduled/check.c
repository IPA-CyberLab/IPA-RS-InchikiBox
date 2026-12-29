// Exercise two phases of the same approved DLL. This file is for
// isolated, self-authored packages only. No host installer is called.
#include "../msipkg/api.h"
API W MsiGetLanguage(D);
API int MsiGetMode(D, D);
API D MsiDoActionW(D, const W *);
API D MsiSetMode(D, D, int);
API D MsiGetTargetPathW(D, const W *, W *, D *);
static volatile const unsigned char pad[8192] = {[8191] = 87};
// Require image relocation alongside the first DLL at the same preferred base.
static const volatile unsigned char *volatile marker = pad;
static int attached;
int __stdcall DllMain(void *module, D reason, void *reserved) {
    (void)reserved;
    if (reason == 1)
        attached = module && marker == pad && marker[8191] == 87;
    if (!reason)
        attached = 0;
    return reason != 1 || attached;
}
static int property(D session, const W *key, const W *expected) {
    W value[80];
    value[0] = 5;
    D n = 80;
    return !MsiGetPropertyW(session, key, value, &n) && n < 80 && !value[n] && same(value, expected);
}
__declspec(dllexport) D __stdcall Check(D h) {
    if (!attached || MsiGetMode(h, 16) || !MsiGetMode(h, 8) ||
        MsiGetLanguage(0) || MsiGetLanguage(h) != 1041 ||
        !property(h, L"ProductLanguage", L"1041") || !property(h, L"Privileged", L"1") ||
        MsiSetPropertyW(h, L"ALLREADY", L"1") || MsiSetPropertyW(h, L"ASSIGNED", L"1"))
        return 1603;
    return 0;
}
__declspec(dllexport) D __stdcall Scheduled(D h) {
#if defined(__aarch64__)
    const W *code = L"{FC7CCCA8-057A-4327-BC5B-B63AECBB4544}";
#else
    const W *code = L"{805A3353-E221-4128-9AD9-FCBA080EF146}";
#endif
    if (!attached || !MsiGetMode(h, 16) || MsiGetMode(h, 17) || MsiGetMode(h, 18) ||
        MsiGetMode(h, 8) || MsiGetMode(h, 3) || MsiGetMode(0, 16) ||
        MsiGetLanguage(h) != 1041 || MsiGetActiveDatabase(h) ||
        !property(h, L"ProductCode", code) || !property(h, L"UserSID", L"") ||
        !property(h, L"ALLREADY", L"") || !property(h, L"Privileged", L"") ||
        !property(h, L"ProductLanguage", L"") || !property(h, L"RunScheduled", L""))
        return 1603;
    W out[128];
    D n = 128;
    if (MsiSetPropertyW(h, L"ALLREADY", L"2") != 50 || MsiSetMode(h, 6, 1) != 50 ||
        MsiDoActionW(h, L"InstallFinalize") != 50 || MsiCloseHandle(h) != 6 ||
        MsiGetTargetPathW(h, L"TARGETDIR", out, &n) != 50)
        return 1603;
    D r = MsiCreateRecord(1);
    if (!r || MsiRecordSetStringW(r, 0, L"[#First]") ||
        MsiFormatRecordW(h, r, out, &n) != 50 ||
        MsiRecordSetStringW(r, 0, L"[ProductCode][ProductLanguage][UserSID]") ||
        MsiFormatRecordW(h, r, out, &n) || !same(out, code))
        return 1603;
    n = 128;
    if (MsiRecordSetStringW(r, 0, L"[1]/[CustomActionData][ALLREADY]") ||
        MsiRecordSetStringW(r, 1, L"data") || MsiFormatRecordW(h, r, out, &n) ||
        MsiCloseAllHandles() != 1 || MsiCloseHandle(r) != 6 || !MsiGetMode(h, 16))
        return 1603;
    if (property(h, L"CustomActionData", L"1041/1") && same(out, L"data/1041/1"))
        return 1602;
    if (property(h, L"CustomActionData", L"1041/0") && same(out, L"data/1041/0"))
        return 0;
    return 1603;
}
