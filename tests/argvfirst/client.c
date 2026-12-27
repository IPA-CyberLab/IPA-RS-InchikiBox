#include "api.h"
void start(void) {
    observe(L"app a\tb  ");
    observe(L"\"sp ace\"next x");
    observe(L" a b");
    observe(L"\"\" tail");
    observe(L"p\"q r\" s");
    observe(L"\"un closed");
    observe(L"\t \t");
    done();
}
