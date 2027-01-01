// Only the synthetic code from the unpublished-product probe.
#include "api.h"
static char id[39], str[8];
static W text[8];
static D len;
static void reset(void) {
    len = 8;
    str[0] = '!';
    str[7] = '?';
    text[0] = 0x5555;
    text[7] = 0x7777;
}
static void report(D status) {
    if (pos)
        append(",");
    number(status);
    append(",");
    number(len);
    append(",");
    number(str[0] == '!' && str[7] == '?' && text[0] == 0x5555 && text[7] == 0x7777);
    reset();
}
void start(void) {
    narrow(id, unseen);
    reset();
    report(MsiSourceListGetInfoA(id, 0, Machine, Product, "PackageName", str, &len));
    report(MsiSourceListGetInfoW(unseen, 0, Machine, Product, L"LastUsedSource", text, &len));
    report(MsiSourceListGetInfoW(unseen, 0, Machine, Product, L"LastUsedType", 0, &len));
    report(MsiSourceListGetInfoA(id, 0, Machine, Product, "PackageName", 0, 0));
    report(MsiSourceListEnumSourcesA(id, 0, Machine, Network, 0, str, &len));
    report(MsiSourceListEnumSourcesW(unseen, 0, Machine, URL, 0, text, &len));
    report(MsiSourceListEnumSourcesW(unseen, 0, Machine, Network, 0, 0, 0));
    report(MsiSourceListEnumSourcesA(id, 0, Machine, URL, 0, 0, &len));
    report(MsiSourceListGetInfoW(unseen, 0, 0, Product, L"PackageName", text, &len));
    report(MsiSourceListGetInfoA(id, 0, Machine, Product, "LastUsedSource", str, 0));
    report(MsiSourceListEnumSourcesW(unseen, 0, Machine, Network | URL, 0, text, &len));
    report(MsiSourceListEnumSourcesA(id, 0, Machine, Network, 0, str, 0));
    finish(0);
}
