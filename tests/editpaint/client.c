// Natural-sized and 3:2 IB16 faces on both EDIT paths, including selected text.
#include "../editfont/api.h"
void start(void) {
    H p = root(DefWindowProcW);
    H a = child(p, 1, L"EDIT", L"A日本", Visible | AutoH, 0, 0, 160, 48);
    H b = child(p, 2, L"EDIT", L"\r\nA日本", Visible | Multi | Keep, 0, 48, 160, 48);
    H f = large_font(), g = CreateFontW(-16, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    CHECK(f && g, 3);
#ifdef _M_ARM64
    H top = g, bottom = f;
#else
    H top = f, bottom = g;
#endif
    SendMessageW(a, SetFont, (Word)top, 0);
    SendMessageW(b, SetFont, (Word)bottom, 0);
    CHECK(current(a) == top && current(b) == bottom, 4);
    SendMessageW(b, Select, 2, 5);
    ShowWindow(p, 5);
    CHECK(UpdateWindow(p), 5);
    CHECK(DestroyWindow(p) && DeleteObject(f) && DeleteObject(g), 6);
    ExitProcess(0);
}
