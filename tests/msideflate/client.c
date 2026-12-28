// InchikiBox-only setup and restart probe. Both the valid and deliberately
// corrupt packages are derived from the embedded, self-authored test data.
#include "../msipkg/api.h"
#include <fixture.h>
API D MsiInstallProductW(const W *, const W *);
API D GetFileAttributesW(const W *);
API D GetLastError(void);
API int ReadFile(Q, void *, D, D *, void *);
API Q GetStdHandle(D);
static const W local[] = L"Files.msi";
static B scratch[sizeof(package)];
static void contents(const W *path, const char *value, D length) {
    Q h = CreateFileW(path, 0x80000000, 1, 0, 3, 0x80, 0);
    CHECK(h != ~0ull, 20);
    D n = 0;
    CHECK(ReadFile(h, scratch, length + 1, &n, 0) && n == length, 21);
    CHECK(CloseHandle(h), 22);
    for (D i = 0; i < n; i++)
        CHECK(scratch[i] == (B)value[i], 23);
    CHECK(WriteFile(GetStdHandle(-11), scratch, length, &n, 0) && n == length, 24);
}
static void corrupt(D at) {
    scratch[at] ^= 1;
    create(local, scratch, sizeof(package));
    scratch[at] ^= 1;
    CHECK(MsiInstallProductW(local, 0) == 1603, 30);
    CHECK(GetFileAttributesW(L"GuestApp") == ~0u && GetLastError() == 2, 31);
    CHECK(DeleteFileW(local), 32);
}
void start(void) {
    if (!private_profile()) {
        CHECK(!CoInitializeEx(0, 2), 14);
        D pos = 0;
        for (D i = 0; i < sizeof(package); i++) {
            scratch[i] = package[i];
            if (i + 131 <= sizeof(package) && package[i] == 'M' && package[i + 1] == 'S' &&
                package[i + 2] == 'C' && package[i + 3] == 'F') {
                CHECK(!pos, 15);
                pos = i;
            }
        }
        CHECK(pos && scratch[pos + 97] == 'C', 16);
        corrupt(pos + 97); // invalid MSZIP signature
        corrupt(pos + 60); // cabinet ID does not match the MSI File key
        create(local, package, sizeof(package));
        CHECK(!MsiInstallProductW(local, L"TARGETDIR=\"C:\\Inchiki\""), 33);
        CHECK(MsiInstallProductW(local, 0) == 1603, 34);
        CHECK(DeleteFileW(local), 35);
        CoUninitialize();
    }
    contents(L"GuestApp\\One.txt", PAYLOAD_A, sizeof(PAYLOAD_A) - 1);
    contents(L"GuestApp\\Two.txt", PAYLOAD_B, sizeof(PAYLOAD_B) - 1);
    ExitProcess(0);
}
