// Observe the same logical rectangle inside two levels of child windows.
// Only the private workspace requests on-screen drawing.
#include "../caret/api.h"
typedef U D;
typedef H Q;
#include "../msipkg/report.h"
API int MoveWindow(H, int, int, int, int, int);
API const W *GetCommandLineW(void);
static int option(void) {
    const W *cmd = GetCommandLineW();
    U count = 0;
    while (cmd[count])
        count++;
    static const W suffix[] = L" inchiki-frames";
    const U n = sizeof suffix / sizeof *suffix - 1;
    if (count < n)
        return 0;
    for (U i = 0; i < n; ++i)
        if (cmd[count - n + i] != suffix[i])
            return 0;
    return 1;
}
static H child(H parent, int x, int y, int w, int h, Word id) {
    H result = CreateWindowExW(0, L"InchikiCaret", L"", 0x50000000, x, y, w, h, parent, (H)id,
                               GetModuleHandleW(0), 0);
    CHECK(result, 4);
    return result;
}
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static void snapshot(H target, int result) {
    Info info = {.bytes = sizeof info};
    Point p = {95, 96};
    CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &info), 6);
    field(!!result);
    field(info.caret == target ? 1 : info.caret ? 2 : 0);
    field(info.flags & 1);
    field((W)info.rect.x);
    field((W)info.rect.y);
    field((W)info.rect.right);
    field((W)info.rect.bottom);
    field(!!GetCaretPos(&p));
    field((W)p.x);
    field((W)p.y);
}
static void fill(H h) {
    H dc = GetDC(h), brush = CreateSolidBrush(0x123456);
    Rect r = {0, 0, 80, 44};
    CHECK(dc && brush && FillRect(dc, &r, brush), 10);
    CHECK(DeleteObject(brush) && ReleaseDC(h, dc), 11);
}
void start(void) {
#ifdef _M_ARM64
    enum { X = 640 };
#else
    enum { X = 48 };
#endif
    int draw = option();
    H root = popup(draw ? X : -172, draw ? 48 : -152);
    H pane = child(root, 8, 5, 30, 16, 11);
    H text = child(pane, 27, 10, 10, 8, 12);
    ShowWindow(root, 8);
    if (draw)
        fill(root);
    snapshot(text, CreateCaret(text, 0, 5, 8));
    snapshot(text, SetCaretPos(1, 1));
    snapshot(text, ShowCaret(text));
    snapshot(text, HideCaret(pane));
    snapshot(text, MoveWindow(pane, 22, 9, 30, 16, 0));
    snapshot(text, MoveWindow(text, -2, -3, 10, 8, 0));
    snapshot(text, ShowWindow(pane, 0));
    snapshot(text, ShowWindow(pane, 8));
    snapshot(text, DestroyWindow(text));
    H other = child(pane, 4, 4, 12, 8, 13);
    snapshot(other, ShowCaret(other));
    snapshot(other, CreateCaret(other, 0, 1, 3));
    snapshot(other, SetCaretPos(3, 1));
    snapshot(other, ShowCaret(other));
    snapshot(other, DestroyWindow(pane));
    CHECK(DestroyWindow(root), 12);
    if (draw)
        ExitProcess(0);
    finish(0);
}
