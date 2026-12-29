// Request offline extraction only, using one operator-supplied argument.
#include "../msipkg/output.h"
API D IbSelectPackageFilesW(const W *, const W *);
void start(void) {
    const W *cmd = GetCommandLineW(), *arg = 0;
    for (; *cmd; cmd++)
        if (*cmd == ' ') {
            CHECK(!arg, 10);
            arg = cmd + 1;
        }
    D status = IbSelectPackageFilesW(L"D:\\Package.msi", arg);
    append("IbSelectPackageFiles=");
    number(status);
    finish(status ? 1 : 0);
}
