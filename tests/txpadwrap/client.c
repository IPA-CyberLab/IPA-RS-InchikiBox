#include "../txsqueeze/wrap.h"
void start(void) {
    prepare();
    probe(L"XX   XX", 0, -1);
    probe(L"XX   XX", 0, 0);
    probe(L"XX   XX", 1, -1);
    probe(L"XX   XX", 1, 0);
    probe(L"XX   XX", 2, -1);
    probe(L"XX   XX", 2, 0);
    probe(L"XX   XX", 3, 0);
    probe(L"XX  XX  XX", 0, 0);
    probe(L"XX  XX  XX", 1, 0);
    finish();
}
