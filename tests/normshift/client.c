// The incoming mark may compose with a decomposed base, a previous
// intermediate starter, or neither. Include a preceding surrogate pair.
#include "../normshort/api.h"
void start(void) {
    test(NFC, L"\x00fc\x0323Z", 3, 1);
    test(NFC, L"\x00e0\x0327Z", 3, 1);
    test(NFC, L"\x00e1\x0328Z", 3, 1);
    test(NFC, L"\x1eae\x031bZ", 3, 1);
    test(NFC, L"\x1eda\x0323Z", 3, 1);
    test(NFC, L"\x00e9\x0327Z", 3, 1);
    test(NFC, L"\x00ea\x0323Z", 3, 1);
    test(NFC, L"\xd83d\xde00\x00f2\x0323Z", 5, 3);
    test(NFC, L"\x304b\x3099\x0315\x0323Z", 5, 2);
    finish();
}
