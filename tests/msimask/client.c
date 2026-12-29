// The database, properties and keys in this test are our own. Use only
// a temporary session that ignores machine state. Do not execute INSTALL.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiDoActionW(D, const W *);
API D MsiDoActionA(D, const char *);
static const W filename[] = L"Validate.msi";
static W path[512];
static void probe(D h, const char *name, const W *mask, const W *key,
                  const W *prior, int wide) {
    CHECK(!MsiSetPropertyW(h, L"ProductID", prior), 17);
    CHECK(!MsiSetPropertyW(h, L"PIDTemplate", mask), 18);
    CHECK(!MsiSetPropertyW(h, L"PIDKEY", key), 19);
    D result = wide ? MsiDoActionW(h, L"ValidateProductID") : MsiDoActionA(h, "ValidateProductID");
    W value[64];
    D n = 64;
    CHECK(!MsiGetPropertyW(h, L"ProductID", value, &n) && n < 64, 20);
    append(name);
    number(result);
    append("/");
    for (D i = 0; i < n; ++i) {
        CHECK(value[i] >= 32 && value[i] < 127 && pos < sizeof(out), 21);
        out[pos++] = value[i];
    }
    D left = 64;
    CHECK(!MsiGetPropertyW(h, L"PIDKEY", value, &left) && left < 64, 22);
    append(",");
    number(left);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 8);
    create(filename, package, sizeof(package));
    D n = GetFullPathNameW(filename, 512, path, 0);
    CHECK(n && n < 512, 9);
    D h = 0;
    CHECK(!MsiOpenPackageExW(path, 1, &h), 13);
    probe(h, "digit=", L"##-##", L"1234", 0, 1);
    probe(h, " dash=", L"##-##", L"12-34", 0, 0);
    probe(h, " extra=", L"##-##", L"12534", 0, 1);
    probe(h, " other=", L"##A##", L"1234", 0, 0);
    probe(h, " fixed=", L"##A##", L"12A34", 0, 1);
    probe(h, " underscore=", L"#_#", L"42", 0, 0);
    probe(h, " middle=", L"#=#", L"321", 0, 1);
    probe(h, " end=", L"##=", L"94", 0, 0);
    probe(h, " endchar=", L"##=", L"42z", 0, 1);
    probe(h, " hyphen=", L"##=", L"42-", 0, 0);
    probe(h, " suffix=", L"##XYZ", L"11", 0, 1);
    probe(h, " prefix=", L"XYZ##", L"11", 0, 0);
    probe(h, " inside=", L"<##-##>", L"1234", 0, 1);
    probe(h, " pair=", L"##&&", L"93WX", 0, 0);
    probe(h, " alternate=", L"#%&?", L"19WX", 0, 1);
    probe(h, " bare=", L"<##>", L"98", 0, 0);
    CHECK(!MsiCloseHandle(h) && DeleteFileW(filename), 14);
    CoUninitialize();
    finish(0);
}
