// Read public registration fields only. No install action or executable
// from the product is invoked. Report lengths and boolean switches.
#include "../msipkg/output.h"
static void field(D handle, const W *name, const char *label, int flag) {
    W text[512];
    D n = sizeof(text) / sizeof(W);
    CHECK(!MsiGetPropertyW(handle, name, text, &n), 12);
    append(label);
    append("=");
    if (flag)
        append(!n ? "-" : n == 1 && text[0] == '1' ? "1" : n == 1 && text[0] == '0' ? "0" : "?");
    else
        number(n);
    append(" ");
}
void start(void) {
    D h = 0;
    CHECK(!CoInitializeEx(0, 2) && !MsiOpenPackageW(L"D:\\Package.msi", &h), 10);
    field(h, L"ARPSYSTEMCOMPONENT", "ARPSYSTEMCOMPONENT", 1);
    field(h, L"ARPNOMODIFY", "ARPNOMODIFY", 1);
    field(h, L"ARPNOREPAIR", "ARPNOREPAIR", 1);
    field(h, L"ARPNOREMOVE", "ARPNOREMOVE", 1);
    field(h, L"ARPPRODUCTICON", "ARPPRODUCTICON", 0);
    field(h, L"ARPHELPLINK", "ARPHELPLINK", 0);
    field(h, L"ARPHELPTELEPHONE", "ARPHELPTELEPHONE", 0);
    field(h, L"ARPCONTACT", "ARPCONTACT", 0);
    field(h, L"ARPCOMMENTS", "ARPCOMMENTS", 0);
    field(h, L"ARPINSTALLLOCATION", "ARPINSTALLLOCATION", 0);
    field(h, L"ARPREADME", "ARPREADME", 0);
    field(h, L"ARPSIZE", "ARPSIZE", 0);
    field(h, L"ARPURLINFOABOUT", "ARPURLINFOABOUT", 0);
    field(h, L"ARPURLUPDATEINFO", "ARPURLUPDATEINFO", 0);
    field(h, L"ProductCode", "ProductCode", 0);
    field(h, L"UpgradeCode", "UpgradeCode", 0);
    field(h, L"ProductVersion", "ProductVersion", 0);
    field(h, L"ProductLanguage", "ProductLanguage", 0);
    field(h, L"ProductName", "ProductName", 0);
    field(h, L"Manufacturer", "Manufacturer", 0);
    field(h, L"ALLUSERS", "ALLUSERS", 1);
    CHECK(!MsiCloseHandle(h), 13);
    CoUninitialize();
    finish(0);
}
