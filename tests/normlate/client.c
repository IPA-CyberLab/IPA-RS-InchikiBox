// An accent may be reused in an earlier segment, or be followed by a
// second mark or a normal starter. Preserve the first overflow position.
#include "../normshort/api.h"
#define probe(a, cap) test(NFC, a, COUNT(a) - 1, cap)
void start(void) {
    probe(L"\x00ea\x0323\x00ea\x0323", 1);
    probe(L"\x00ea\x0323\x00ea\x0323", 2);
    probe(L"\x00ea\x0323\x00ea\x0323", 3);
    probe(L"\x00ea\x0323\x0323", 2);
    probe(L"\x00ea\x0323\x0300", 4);
    probe(L"\x00ea\x0323\x304b\x3099", 2);
    probe(L"\x304b\x3099\x00ea\x0323", 2);
    probe(L"\x304b\x3099\x00ea\x0323", 3);
    probe(L"\x00ea\x0323\xd83d\xde00", 2);
    finish();
}
