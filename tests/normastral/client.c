// Compare cut points around an intact pair and supplementary decompositions.
#include "../normshort/api.h"
void start(void) {
    test(NFC, L"A\xd83d\xde00Z", 4, 1);
    test(NFD, L"A\xd83d\xde00Z", 4, 1);
    test(NFD, L"A\xd83d\xde00Z", 4, 2);
    test(NFKD, L"A\xd834\xdd5eZ", 4, 1);
    test(NFKD, L"A\xd834\xdd5eZ", 4, 2);
    test(NFKD, L"A\xd834\xdd5eZ", 4, 3);
    test(NFKD, L"A\xd834\xdd5eZ", 4, 4);
    test(NFKC, L"A\xd835\xdc00Z", 4, 1);
    test(NFKC, L"A\xd835\xdc00Z", 4, 2);
    finish();
}
