// The shared desktop shows both sizes in opposite order on the two ISAs.
#include "../ctrlfont/api.h"
void start(void) {
    H p = root(DefWindowProcW);
    H a = child(p, 1, L"STATIC", L"&A日本", 0x10000201, 0, 0, 160, 48);
    H b = child(p, 2, L"BUTTON", L"A日&本", 0x10000000, 0, 48, 160, 48);
    H f = large_font();
    CHECK(f, 3);
#ifdef _M_ARM64
    H chosen = b, other = a;
#else
    H chosen = a, other = b;
#endif
    SendMessageW(chosen, SetFont, (Word)f, 0);
    CHECK(current(chosen) == f && !current(other), 4);
    ShowWindow(p, 5);
    CHECK(UpdateWindow(p) && current(chosen) == f, 5);
    CHECK(DestroyWindow(p) && DeleteObject(f), 6);
    ExitProcess(0);
}
