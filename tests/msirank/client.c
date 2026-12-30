// Mounted read-only cabinet. Documents is shared by Main and Extras.
#include "../msilevel/api.h"
API D GetFileAttributesW(const W *);
static D session;
static int state(const W *key, int feature) {
    int old = -2, action = -2;
    D status = feature ? MsiGetFeatureStateW(session, key, &old, &action)
                       : MsiGetComponentStateW(session, key, &old, &action);
    CHECK(!status && old == 2, 19);
    return action;
}
static void check(int main, int extra, int document, int addendum, D step) {
    CHECK(state(L"Main", 1) == main && state(L"Extras", 1) == extra, step);
    CHECK(state(L"Documents", 0) == document && state(L"Addendum", 0) == addendum, step + 1);
    CHECK(MsiEvaluateConditionW(session, L"&Extras=3") == (extra == 3), step + 2);
    CHECK(MsiEvaluateConditionW(session, L"$Addendum=3") == (addendum == 3), step + 3);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 8);
    CHECK(!MsiOpenPackageW(L"D:\\Package.msi", &session), 9);
    D h = session;
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki"), 10);
    CHECK(!MsiSetPropertyW(h, L"EXTRAS", L"off"), 11);
    cost(h);
    check(3, -1, 3, -1, 20);
    CHECK(!MsiSetInstallLevel(h, 2), 24);
    check(3, 3, 3, 3, 25);
    CHECK(!MsiSetFeatureStateA(h, "Extras", 2), 29);
    check(3, 2, 3, -1, 30);
    CHECK(MsiSetFeatureStateW(h, L"Extras", 4) == 50, 34);
    CHECK(MsiSetFeatureStateA(h, "extraS", 3) == 1606, 35);
    CHECK(MsiSetInstallLevel(h, 32768) == 87, 36);
    check(3, 2, 3, -1, 37);
    CHECK(!MsiSetInstallLevel(h, 0), 41);
    check(3, 3, 3, 3, 42);
    CHECK(!MsiSetFeatureStateW(h, L"Main", 2), 46);
    check(2, 2, -1, -1, 47);
    CHECK(MsiSetFeatureStateW(h, L"Extras", 3) == 1627, 51);
    CHECK(!MsiSetFeatureStateA(h, "Main", 3), 52);
    check(3, 3, 3, 3, 53);
    CHECK(!MsiSetInstallLevel(h, 1), 57);
    check(3, -1, 3, -1, 58);
    CHECK(!MsiSetPropertyW(h, L"OMITDOC", L"1"), 62);
    cost(h);
    CHECK(!MsiSetInstallLevel(h, 2), 63);
    check(3, 3, 3, -1, 64);
    CHECK(!MsiSetPropertyW(h, L"EXTRAS", L"none"), 68);
    cost(h);
    CHECK(!MsiSetInstallLevel(h, 32767), 69);
    CHECK(MsiSetFeatureStateW(h, L"Extras", 3) == 1627, 70);
    check(3, -1, 3, -1, 71);
    // An ordinary handle in query mode has no installer service. A
    // restricted open separately denies INSTALL even before that check.
    CHECK(MsiDoActionW(h, L"INSTALL") == 1601, 75);
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 78);
    CHECK(!MsiCloseHandle(h) && MsiSetInstallLevel(h, 1) == 6, 76);
    CHECK(!MsiOpenPackageExW(L"D:\\Package.msi", 1, &h), 79);
    CHECK(MsiDoActionW(h, L"INSTALL") == 5, 80);
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul && !MsiCloseHandle(h), 81);
    CoUninitialize();
    D n;
    CHECK(WriteFile(GetStdHandle(-11), "rank", 4, &n, 0) && n == 4, 77);
    ExitProcess(0);
}
