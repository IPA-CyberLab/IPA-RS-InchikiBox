#include "../normshort/api.h"
void start(void) {
    test(NFC, L"AB\xdc00", 3, 1);
    test(NFC, L"AB\xdc00", 3, 2);
    test(NFC, L"AB\xdc00", 3, 3);
    test(NFC, L"AB\xffff", 3, 2);
    test(NFD, L"\x304c\xdc00", 2, 1);
    test(NFD, L"\x304c\xdc00", 2, 2);
    test(NFC, L"Z\x304b\x3099\xd800", 4, 4);
    test(NFC, L"x\xd83d\xde00\xd800Z", 5, 4);
    test(NFKC, L"\xff76\xff9e\xffff", 3, 1);
    finish();
}
