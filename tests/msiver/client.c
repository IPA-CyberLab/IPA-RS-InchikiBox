// Ask a restricted Installer session about its version view. The only
// input is the existing hash-pinned package from our database tests.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
static W absolute[512];
static const W file[] = L"VersionInfo.msi";
static void field(D h, const char *prefix, const W *name) {
    W text[32];
    D n = 32;
    CHECK(!MsiGetPropertyW(h, name, text, &n) && n < 32, 23);
    append(prefix);
    for (D i = 0; i < n; i++) {
        CHECK((text[i] == '.' || (text[i] >= '0' && text[i] <= '9')) && pos < sizeof(out), 24);
        out[pos++] = text[i];
    }
}
void start(void) {
    D session;
    CHECK(!CoInitializeEx(0, 2), 9);
    create(file, package, sizeof(package));
    D n = GetFullPathNameW(file, 512, absolute, 0);
    CHECK(n && n < 512, 20);
    CHECK(!MsiOpenPackageExW(absolute, 1, &session), 21);
    field(session, "VersionNT=", L"VersionNT");
    field(session, " VersionNT64=", L"VersionNT64");
    field(session, " WindowsBuild=", L"WindowsBuild");
    field(session, " SP=", L"ServicePackLevel");
    field(session, " MSI=", L"VersionMsi");
    field(session, " type=", L"MsiNTProductType");
    field(session, " UI=", L"UILevel");
    field(session, " x64=", L"Msix64");
    field(session, " amd64=", L"MsiAMD64");
    field(session, " arm64=", L"Arm64");
    append(" gate=");
    number(MsiEvaluateConditionW(session,
                                 L"VersionNT > 400 OR (VersionNT = 400 AND ServicePackLevel > 3)"));
    CHECK(!MsiCloseHandle(session), 25);
    CHECK(DeleteFileW(file), 26);
    CoUninitialize();
    finish(0);
}
