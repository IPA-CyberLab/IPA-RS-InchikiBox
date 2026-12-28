#include "api.h"
static W path[512];
static char text[1024];
static void image(H h) {
    U n = GetModuleFileNameW(h, path, COUNT(path));
    U m = GetModuleFileNameA(h, text, COUNT(text));
    CHECK(n && m && n < COUNT(path) && m < COUNT(text), 1);
    classify(path, text);
}
void start(void) {
    image(0);
    H library = GetModuleHandleW(L"kernel32.dll");
    CHECK(library, 2);
    image(library);
    classify(L"Missing-Inchiki-5C24.exe", "Missing-Inchiki-5C24.exe");
    done();
}
