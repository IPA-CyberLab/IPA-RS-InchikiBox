#include "api.h"
void start(void) {
    test(NFC, L"A\x0301Z", 3, 1);
    test(NFC, L"a\x0315\x0300Z", 4, 1);
    test(NFC, L"a\x0315\x0300Z", 4, 2);
    test(NFD, L"a\x0315\x0300Z", 4, 2);
    test(NFD, L"\x0315\x0300\x0316\x0301", 4, 1);
    test(NFD, L"\x0315\x0300\x0316\x0301", 4, 3);
    test(NFD, L"\xd7a3X", 2, 2);
    test(NFKD, L"x\x33cdZ", 3, 3);
    test(NFKD, L"\xd834\xdd5eX", 3, 2);
    finish();
}
