#include "../argvfirst/api.h"
void start(void) {
    for (U n = 0; n <= 6; ++n) {
        W text[24] = L"p ";
        for (U i = 0; i < n; ++i)
            text[2 + i] = '\\';
        const W suffix[] = L"\"a b\" c";
        for (U i = 0; i < COUNT(suffix); ++i)
            text[n + 2 + i] = suffix[i];
        observe(text);
    }
    observe(L"p \\\\x\\y\\");
    done();
}
