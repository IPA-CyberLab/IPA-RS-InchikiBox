#include "../txsqueeze/wrap.h"
void start(void) {
    prepare();
    probe(L"XX ", 0, -1);
    probe(L"XX ", 0, 0);
    probe(L"XX ", 0, 1);
    probe(L"XX ", 1, 0);
    probe(L"XX  ", 0, 0);
    probe(L"XX  ", 1, 0);
    probe(L"XX  ", 2, 0);
    probe(L"XX \r\nXX", 0, 0);
    probe(L"XX\r\nXX ", 0, 0);
    finish();
}
