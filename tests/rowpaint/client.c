// Both ABIs draw two list rows and one combo selection with opposite sizes.
#include "../rowfont/api.h"
void start(void) {
    H p = root(DefWindowProcW);
    H a = child(p, 1, L"LISTBOX", L"", Visible, 0, 0, 160, 48);
    H b = child(p, 2, L"COMBOBOX", L"", Visible | 3, 0, 48, 160, 48);
    H f = large_font();
    CHECK(f, 3);
    for (int i = 0; i < 2; i++)
        CHECK((int)SendMessageW(a, LbAdd, 0, (Word)L"A日本") == i, 4);
    CHECK(read_item(a, LbSet, 1) == 1, 5);
    CHECK(!SendMessageW(b, CbAdd, 0, (Word)L"A日本") && !read_item(b, CbSet, 0), 6);
#ifdef _M_ARM64
    H chosen = b, other = a;
#else
    H chosen = a, other = b;
#endif
    SendMessageW(chosen, SetFont, (Word)f, 0);
    CHECK(current(chosen) == f && !current(other), 7);
    ShowWindow(p, 5);
    CHECK(UpdateWindow(p), 8);
    CHECK(DestroyWindow(p) && DeleteObject(f), 9);
    ExitProcess(0);
}
