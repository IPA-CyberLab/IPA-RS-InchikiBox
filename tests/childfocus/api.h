// All USER and GDI tests use our own windows. Default to an off-screen popup.
#include "../childtree/api.h"
typedef struct {
    U bytes, flags;
    H active, focus, capture, menu, move, caret;
    Rect rect;
} Info;
typedef struct {
    H window, after;
    int x, y, width, height;
    U flags;
} Position;
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    unsigned char reserved[32];
} Paint;
_Static_assert(sizeof(Info) == 72 && sizeof(Position) == 40 && sizeof(Paint) == 72,
               "64-bit desktop structures");
API H GetFocus(void);
API H SetFocus(H);
API H GetCapture(void);
API H SetCapture(H);
API int ReleaseCapture(void);
API H GetActiveWindow(void);
API H SetActiveWindow(H);
API int GetGUIThreadInfo(U, Info *);
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API int InvalidateRect(H, const Rect *, int);
API int ValidateRect(H, const Rect *);
API int GetUpdateRect(H, Rect *, int);
API int GetClipBox(H, Rect *);
API int PtVisible(H, int, int);
API U SetPixel(H, int, int, U);
API int GdiFlush(void);
static inline H open_view(Proc proc) {
#ifdef VISIBLE_VIEW
    return start_tree(proc, proc);
#else
    setup(parent_name, proc, 0, 8);
    setup(child_name, proc, 0, 8);
    H h =
        CreateWindowExW(0, parent_name, L"階層", 0x80000000, -150, -100, 128, 72, 0, 0, owner(), 0);
    CHECK(h, 2);
    return h;
#endif
}
static inline H shown(H parent, U id) {
    return add(parent, id, L"表示中", 5, 4, 50, 32, Visible, 0);
}
static inline U pack(H a, H b, H c, H d) {
    return number(a) + (number(b) << 8) + (number(c) << 16) + (number(d) << 24);
}
static inline void bounds(const Rect *r) {
    note(r->x);
    note(r->y);
    note(r->right);
    note(r->bottom);
}
static inline U dirty(H h) {
    Rect r;
    U status = !!GetUpdateRect(h, &r, 0);
    note(status);
    bounds(&r);
    return status;
}
static inline void reset_view(H h) {
    CHECK(UpdateWindow(h) && ValidateRect(h, 0), 7);
}
