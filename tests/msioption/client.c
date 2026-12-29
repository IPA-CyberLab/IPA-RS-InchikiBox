// Exercise the public MsiInstallProduct command line through either ABI.
// Never call the system installer on a reference computer.
#include "../msipkg/output.h"
API D MsiInstallProductW(const W *, const W *);
API D MsiInstallProductA(const char *, const char *);
void start(void) {
    const W *arg = GetCommandLineW();
    while (*arg && *arg != ' ')
        ++arg;
    if (*arg)
        ++arg;
    D status;
    if (arg[0] == 'A' && arg[1] == ':') {
        char text[100];
        D pos = 0;
        arg += 2;
        while (*arg) {
            CHECK(pos + 1 < sizeof text && *arg < 128, 10);
            text[pos++] = (char)*arg++;
        }
        text[pos] = 0;
        status = MsiInstallProductA("D:\\Package.msi", text);
    } else {
        status = MsiInstallProductW(L"D:\\Package.msi", arg);
    }
    append("MsiInstallProduct=");
    number(status);
    finish(status ? 1 : 0);
}
