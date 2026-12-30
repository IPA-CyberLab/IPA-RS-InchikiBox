// Displace one or more existing accents. A full conversion can compose
// again even if the prefix visible on a short write cannot.
#include "../normshort/api.h"
void start(void) {
    test(NFC, L"o\x0302\x0300\x0323Z", 5, 1);
    test(NFC, L"o\x0302\x0300\x0323Z", 5, 2);
    test(NFC, L"\x1ed3\x0323Z", 3, 1);
    test(NFC, L"\x1ed3\x0315\x0323Z", 4, 2);
    test(NFC, L"\x1ed3\x0315\x0323Z", 4, 3);
    test(NFC, L"o\x0302\x0315\x0323Z", 5, 2);
    test(NFC, L"e\x0302\x0301\x0323Z", 5, 1);
    test(NFC, L"a\x0306\x0301\x0323Z", 5, 1);
    test(NFKC, L"\xff4f\x0302\x0300\x0323Z", 5, 1);
    finish();
}
