// A short buffer stops canonical reordering at the first expansion
// that does not fit. Compare starters with and without composition.
#include "../normshort/api.h"
void start(void) {
    test(NFC, L"a\x0300\x0315\x0327Z", 5, 2);
    test(NFC, L"a\x0300\x0315\x0316Z", 5, 2);
    test(NFC, L"a\x0301\x0323\x0315Z", 5, 1);
    test(NFC, L"a\x0300\x0315\x0316\x0323Z", 6, 2);
    test(NFC, L"\x00e0\x0315\x0315\x0323Z", 5, 3);
    test(NFC, L"a\x0301\x0323\x0315Z", 5, 2);
    test(NFC, L"o\x0302\x0300\x0315\x0323Z", 6, 2);
    test(NFC, L"\x0300\x0315\x0323Z", 4, 2);
    test(NFC, L"X\x0315\x0301\x0323Z", 5, 2);
    finish();
}
