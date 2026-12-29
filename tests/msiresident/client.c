#include "../msipkg/output.h"
API D MsiInstallProductW(const W *, const W *);
void start(void) {
    D first = MsiInstallProductW(L"D:\\Package.msi", L"TARGETDIR=\"C:\\Inchiki\"");
    D second = MsiInstallProductW(L"D:\\Package.msi", L"TARGETDIR=\"C:\\Inchiki\"");
    append("first=");
    number(first);
    append(" second=");
    number(second);
    finish(!first && second == 170 ? 0 : 1);
}
