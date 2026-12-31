// Private desktop only. Verify that the standard EDIT's own DC and
// the queue report the same insertion point, including nested hides.
#include "../caret/api.h"
API Word SendMessageW(H, U, Word, Word);
API H SetFocus(H);
API int UpdateWindow(H);
static U color(H edit, Point p) {
    CHECK(UpdateWindow(edit), 4);
    H dc = GetDC(edit);
    CHECK(dc, 5);
    U rgb = GetPixel(dc, p.x, p.y + 3);
    CHECK(ReleaseDC(edit, dc), 6);
    return rgb;
}
static Point locate(H edit, U hidden) {
    Info q = {.bytes = sizeof(Info)};
    Point p;
    CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &q) && GetCaretPos(&p), 7);
    CHECK(q.focus == edit && q.caret == edit && (q.flags & 1) == !hidden, 8);
    CHECK(q.rect.x == p.x && q.rect.y == p.y && q.rect.right == p.x + 1 &&
              q.rect.bottom == p.y + 16,
          9);
    return p;
}
static void inspect(H root, int multi) {
    H edit = CreateWindowExW(0, L"Edit", multi ? L"  \r\n   " : L"      ",
                             0x50000000 | (multi ? 4 : 128), 0, 0, 76, 40, root, (H)1,
                             GetModuleHandleW(0), 0);
    CHECK(edit, 10);
    SetFocus(edit);
    SendMessageW(edit, 0xb1, 1, 1);
    Point a = locate(edit, 0);
    CHECK(color(edit, a) == 0x802400, 11);
    CHECK(HideCaret(0) && HideCaret(edit), 12);
    CHECK(color(edit, a) == 0xffffff, 13);
    U index = multi ? 5 : 2;
    SendMessageW(edit, 0xb1, index, index);
    CHECK(ShowCaret(0), 14);
    Point b = locate(edit, 1);
    CHECK(multi ? b.y > a.y : b.x > a.x, 15);
    CHECK(color(edit, b) == 0xffffff, 16);
    CHECK(ShowCaret(edit) && color(edit, b) == 0x802400, 17);
    CHECK(color(edit, a) == 0xffffff, 18);
    CHECK(SetCaretPos(a.x, a.y) && color(edit, a) == 0x802400, 19);
    CHECK(DestroyCaret() && color(edit, a) == 0xffffff, 20);
    SetFocus(root);
    SetFocus(edit);
    Point again = locate(edit, 0);
    CHECK(again.x == b.x && again.y == b.y && color(edit, b) == 0x802400, 21);
    CHECK(DestroyWindow(edit) && !HideCaret(0), 22);
    Info q = {.bytes = sizeof(Info)};
    CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &q) && !q.caret && !(q.flags & 1), 23);
}
void start(void) {
#ifdef _M_ARM64
    H root = popup(550, 65);
#else
    H root = popup(27, 65);
#endif
    ShowWindow(root, 8);
    inspect(root, 0);
    inspect(root, 1);
    CHECK(DestroyWindow(root), 24);
    ExitProcess(0);
}
