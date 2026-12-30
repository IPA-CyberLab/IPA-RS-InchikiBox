// Does an exact final length leave enough room for intermediate accents?
#include "../normshort/api.h"
void start(void) {
    test(NFC, L"\x00ea\x0323", 2, 1);
    test(NFC, L"\x00ea\x0323", 2, 2);
    test(NFC, L"\x00ea\x0323Z", 3, 2);
    test(NFC, L"o\x0302\x0300\x0323", 4, 2);
    test(NFC, L"o\x0302\x0300\x0323", 4, 3);
    test(NFC, L"o\x0302\x0300\x0323Z", 5, 3);
    test(NFC, L"\x1ed3\x0315\x0323", 3, 3);
    test(NFC, L"\x1ed3\x0315\x0323", 3, 4);
    test(NFKC, L"\xff4f\x0302\x0300\x0323", 4, 2);
    finish();
}
