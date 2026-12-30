// Check relationships across USER and GDI. No theme RGB values, object
// handles or addresses are copied from the reference session.
#include "../ucrtdll/api.h"
typedef Q (*Proc)(H, D, Q, Q);
typedef struct {
    D flags;
    Proc proc;
    int class_bytes, window_bytes;
    H instance, icon, cursor, background;
    const W *menu, *name;
} Class;
typedef struct {
    D style, color;
    Q hatch;
} Brush;
typedef struct {
    int left, top, right, bottom;
} Rect;
API H GetModuleHandleW(const W *);
API W RegisterClassW(const Class *);
API int GetClassInfoW(H, const W *, Class *);
API Q GetClassLongPtrW(H, int);
API H CreateWindowExW(D, const W *, const W *, D, int, int, int, int, H, H, H, H);
API Q DefWindowProcW(H, D, Q, Q);
API int DestroyWindow(H);
API int UnregisterClassW(const W *, H);
API D GetSysColor(int);
API H GetSysColorBrush(int);
API int FillRect(H, const Rect *, H);
API H CreateCompatibleDC(H);
API H CreateDIBSection(H, const void *, D, void **, H, D);
API H SelectObject(H, H);
API D GetObjectType(H);
API int GetObjectW(H, int, void *);
API D GetPixel(H, int, int);
API D SetPixel(H, int, int, D);
API int DeleteObject(H);
API int DeleteDC(H);
static Q window(H w, D msg, Q wp, Q lp) {
    return DefWindowProcW(w, msg, wp, lp);
}
static void sample(H dc, int index) {
    H brush = GetSysColorBrush(index);
    D color = GetSysColor(index);
    note(brush != 0);
    note(GetSysColorBrush(index) == brush);
    note(GetObjectType(brush));
    Brush logical;
    note(GetObjectW(brush, sizeof logical, &logical));
    note(logical.style);
    note(logical.color == color);
    const Rect rect = {3, 4, 7, 9};
    D other = color ^ 0x00ffffff;
    CHECK(SetPixel(dc, 2, 7, other) == other, 4);
    CHECK(SetPixel(dc, 7, 4, other) == other, 5);
    note(FillRect(dc, &rect, (H)(Q)(index + 1)) != 0);
    note(GetPixel(dc, 3, 4) == color);
    note(GetPixel(dc, 6, 8) == color);
    note(GetPixel(dc, 7, 4) == other && GetPixel(dc, 2, 7) == other);
    CHECK(SetPixel(dc, 6, 8, other) == other, 6);
    note(FillRect(dc, &rect, brush) != 0);
    note(GetPixel(dc, 6, 8) == color);
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    static const D info[11] = {40, 52, (D)-40, 0x00200001};
    void *pixels = 0;
    H bitmap = CreateDIBSection(dc, info, 0, &pixels, 0, 0);
    CHECK(dc && bitmap && pixels, 1);
    H old = SelectObject(dc, bitmap);
    CHECK(old, 2);
    sample(dc, 5);
    sample(dc, 8);
    sample(dc, 13);
    sample(dc, 15);
    sample(dc, 26);
    note(!GetSysColorBrush(-1));
    note(!GetSysColor(-1));
    note(!GetSysColorBrush(31));
    note(!GetSysColor(31));
    note(!GetSysColorBrush(25));
    note(!GetSysColor(25));
    H instance = GetModuleHandleW(0);
    Class c = {.name = L"ColorTest", .proc = window, .background = (H)16, .instance = instance};
    CHECK(RegisterClassW(&c), 7);
    H w = CreateWindowExW(0, c.name, L"", 0x80000000, 0, 0, 32, 32, 0, 0, instance, 0);
    CHECK(w, 8);
    Class read;
    CHECK(GetClassInfoW(instance, c.name, &read), 9);
    note(read.background == c.background);
    note(read.background == GetSysColorBrush(15));
    H query = (H)GetClassLongPtrW(w, -10);
    note(query == c.background);
    note(query == GetSysColorBrush(15));
    D bg = GetSysColor(15), other = bg ^ 0xffffff;
    CHECK(SetPixel(dc, 2, 3, other) == other && SetPixel(dc, 32, 32, other) == other, 10);
    note(DefWindowProcW(w, 20, (Q)dc, 0) != 0);
    note(GetPixel(dc, 2, 3) == bg);
    note(GetPixel(dc, 31, 31) == bg);
    note(GetPixel(dc, 32, 32) == other);
    note(DestroyWindow(w) != 0);
    note(UnregisterClassW(c.name, instance) != 0);
    note(SelectObject(dc, old) == bitmap);
    note(DeleteObject(bitmap) != 0);
    note(DeleteDC(dc) != 0);
    finish();
}
