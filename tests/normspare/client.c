// All conversions overflow eventually. Vary space at the reordering step.
#include "../normshort/api.h"
void start(void) {
    test(NFC, L"\x00ea\x0323XYZ", 5, 1);
    test(NFC, L"\x00ea\x0323XYZ", 5, 2);
    test(NFC, L"o\x0302\x0300\x0323XYZ", 7, 2);
    test(NFC, L"o\x0302\x0300\x0323XYZ", 7, 3);
    test(NFC, L"o\x0302\x0315\x0323XYZ", 7, 3);
    test(NFC, L"o\x0302\x0300\x0315\x0323XYZ", 8, 3);
    test(NFC, L"\x1ed3\x0315\x0323XYZ", 6, 4);
    test(NFC, L"\x1ed3\x0315\x0315\x0323XY", 6, 4);
    test(NFC, L"\x1ed3\x0315\x0315\x0323XY", 6, 5);
    finish();
}
