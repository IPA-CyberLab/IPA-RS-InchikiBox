// Observe the spare units after canonical reordering. A supplementary
// character occupies two UTF-16 units even though it starts one segment.
#include "../normshort/api.h"
#define probe(a, cap) test(NFC, a, COUNT(a) - 1, cap)
void start(void) {
    probe(L"\x00ea\x0323", 5);
    probe(L"e\x0302\x0323", 4);
    probe(L"e\x0323\x0302", 4);
    probe(L"\x1ec7\x0323", 4);
    probe(L"\xd83d\xde00\x00ea\x0323", 3);
    probe(L"\xd83d\xde00\x00ea\x0323", 5);
    probe(L"\x00ea\x0315\x0323", 2);
    probe(L"\x00ea\x0315\x0323", 5);
    probe(L"o\x0302\x0300\x0315\x0323", 5);
    finish();
}
