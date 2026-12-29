// Probe feature and component terms in fresh MSI sessions. No INSTALL.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
API D MsiDoActionW(D, const W *);
static W path[512], folder[512];
static const W file[] = L"StateOperands.msi";
static void states(D h, const char *label) {
    static const W *const terms[] = {
        L"&Main", L"!Main", L"$Documents", L"?Documents",
        L"&Absent", L"!Absent", L"$Absent", L"?Absent"};
    static const W *const checks[] = {L"", L"=0", L"=-1", L"=2", L"=3", L"=\"\"", L"<>3"};
    append(label);
    for (D i = 0; i < 8; ++i) {
        if (i)
            append(",");
        W condition[64];
        D n = 0;
        while (terms[i][n]) {
            condition[n] = terms[i][n];
            ++n;
        }
        for (D j = 0; j < 7; ++j) {
            D k = 0;
            do {
                condition[n + k] = checks[j][k];
            } while (checks[j][k++]);
            D result = MsiEvaluateConditionW(h, condition);
            CHECK(result <= 3, 15);
            number(result);
        }
    }
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 8);
    create(file, package, sizeof(package));
    W *base = 0;
    D length = GetFullPathNameW(file, 512, path, &base);
    CHECK(length && length < 500 && base && base > path && base < path + length, 9);
    for (D k = 0; path + k < base; k++)
        folder[k] = path[k];
    D h = 0;
    CHECK(!MsiOpenPackageExW(path, 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", folder), 11);
    states(h, "before=");
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 16);
    states(h, " initialized=");
    CHECK(!MsiDoActionW(h, L"FileCost"), 17);
    states(h, " files=");
    CHECK(!MsiDoActionW(h, L"CostFinalize"), 18);
    states(h, " final=");
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 13);
    CHECK(!MsiCloseHandle(h) && DeleteFileW(file), 12);
    CoUninitialize();
    finish(0);
}
