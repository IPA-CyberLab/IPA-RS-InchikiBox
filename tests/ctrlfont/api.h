#include "../editor/windows.h"
#include "../fontapi/api.h"
API Word SendMessageW(H, U, Word, Word);
API Word SendMessageA(H, U, Word, Word);
API int UpdateWindow(H);
enum { SetFont = 0x30, GetFont = 0x31 };
static H child(H parent, U id, const W *name, const W *title, U flags, int x, int y, int width,
               int height) {
    H h = CreateWindowExW(0, name, title, 0x40000000 | flags, x, y, width, height, parent,
                          (H)(Word)id, GetModuleHandleW(0), 0);
    CHECK(h, 11);
    return h;
}
static H root(Proc proc) {
    Class c = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"子の書体"};
    CHECK(RegisterClassW(&c), 1);
    H p = CreateWindowExW(0, c.name, c.name, 0x80000000, 0, 0, 160, 96, 0, 0, c.instance, 0);
    CHECK(p, 2);
    return p;
}
static H large_font(void) {
    return CreateFontW(-24, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
}
static H current(H h) {
    return (H)SendMessageW(h, GetFont, 0, 0);
}
