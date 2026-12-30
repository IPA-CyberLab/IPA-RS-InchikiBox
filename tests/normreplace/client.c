// Vary the earlier mark when a later one changes the composed starter.
#include "../normshort/api.h"
void start(void) {
    test(NFC, L"a\x0300\x0323Z", 4, 1);
    test(NFC, L"a\x0315\x0300\x0323Z", 5, 2);
    test(NFC, L"a\x0300\x0315\x0323Z", 5, 2);
    test(NFC, L"X\x00e0\x0315\x0323Z", 5, 3);
    test(NFC, L"\x00e0\x0323Z", 3, 1);
    test(NFC, L"\x00e0\x0315\x0323Z", 4, 2);
    test(NFC, L"e\x0301\x0315\x0323Z", 5, 2);
    test(NFC, L"o\x0300\x0315\x0323Z", 5, 2);
    test(NFKC, L"\xff41\x0300\x0315\x0323Z", 5, 2);
    finish();
}
