// Private file extraction, not an MSI product registration or ADMIN action.
#include "../msipkg/output.h"
API D IbStagePackageFilesW(const W *, const W *);
void start(void) {
    D status = IbStagePackageFilesW(L"D:\\Package.msi", 0);
    append("IbStagePackageFiles=");
    number(status);
    finish(status ? 1 : 0);
}
