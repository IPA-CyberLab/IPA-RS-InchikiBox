// Test previous and following combining marks and precomposed alternatives.
#include "../normshort/api.h"
void start(void) {
    test(NFC, L"\x1ed9Z", 2, 1);
    test(NFC, L"\x1ecd\x0302Z", 3, 1);
    test(NFC, L"o\x0323\x0302Z", 4, 1);
    test(NFC, L"o\x0302\x0323Z", 4, 1);
    test(NFC, L"X\x0301\x0323\x1ed9Y", 5, 4);
    test(NFC, L"\x00ea\x0323\x0315Z", 4, 1);
    test(NFC, L"\x00ea\x0323\x0315Z", 4, 2);
    test(NFC, L"\x00ea\x0323\x0315\x0316Z", 5, 1);
    test(NFC, L"\x00ea\x0323\x0300Z", 4, 1);
    finish();
}
