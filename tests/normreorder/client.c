#include "../normshort/api.h"
void start(void) {
    test(NFC, L"a\x0315\x0300\x0323Z", 5, 1);
    test(NFC, L"a\x0315\x0300\x0323Z", 5, 2);
    test(NFC, L"a\x0315\x0300\x0323Z", 5, 3);
    test(NFC, L"\xd83d\xde00\x0315\x0300Z", 5, 1);
    test(NFC, L"\xd83d\xde00\x0315\x0300Z", 5, 2);
    test(NFC, L"\xd83d\xde00\x0315\x0300Z", 5, 3);
    test(NFKC, L"a\x0315\x0300\xfb03Z", 5, 3);
    test(NFKC, L"a\x0315\x0300\xfb03Z", 5, 4);
    test(NFD, L"a\x0315\x0300\x0323Z", 5, 3);
    finish();
}
