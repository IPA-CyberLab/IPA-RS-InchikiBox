// Run only in a private InchikiBox test session with an explicitly
// mounted MSI. Status comes from the service, not from a host launcher.
#include "../msipkg/output.h"
API D MsiInstallProductA(const char *, const char *);
API D MsiInstallProductW(const W *, const W *);
void start(void) {
    D status = private_profile()
                   ? MsiInstallProductA("d:/package.msi", 0)
                   : MsiInstallProductW(L"D:\\Package.msi", L"TARGETDIR=\"C:\\Inchiki\"");
    append("MsiInstallProduct=");
    number(status);
    finish(status ? 1 : 0);
}
