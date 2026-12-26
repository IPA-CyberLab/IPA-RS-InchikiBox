#include "../childfocus/api.h"
// Keep DCs for the parent and two children alive at the same time.
static void set(H dc, U color) {
    Rect all = {-12, -10, 192, 88};
    H brush = CreateSolidBrush(color);
    CHECK(brush && FillRect(dc, &all, brush) && DeleteObject(brush), 11);
}
static void sample(H dc) {
    note(GetPixel(dc, 1, 1));
    note(GetPixel(dc, 7, 9));
    note(GetPixel(dc, 39, 14));
    note(GetPixel(dc, 63, 17));
    note(GetPixel(dc, 91, 28));
    note(GetPixel(dc, 121, 60));
}
void start(void) {
    H r = start_tree(basic, basic), a = shown(r, 10);
    H b = add(r, 20, L"奥", 60, 12, 39, 30, Visible, 0);
    ShowWindow(r, 8);
    reset_view(r);
    reset_view(a);
    reset_view(b);
    H root = GetDC(r), left = GetDC(a), right = GetDC(b);
    CHECK(root && left && right, 9);
    note(root != left);
    note(left != right);
    note(root != right);
    set(root, 0x123456);
    set(left, 0x708192);
    set(right, 0x544332);
    sample(root);
    sample(left);
    sample(right);
    note(SetPixel(left, 2, 5, 0xabcdef));
    note(GetPixel(root, 7, 9));
    note(SetPixel(root, 63, 17, 0x420366));
    note(GetPixel(right, 3, 5));
    note(!!ReleaseDC(a, left));
    sample(root);
    set(right, 0x671203);
    note(!!ReleaseDC(r, root));
    sample(right);
    note(!!ReleaseDC(b, right));
    root = GetDC(r);
    sample(root);
    CHECK(ReleaseDC(r, root), 10);
    finish_tree(r);
}
