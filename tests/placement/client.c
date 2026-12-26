// Hidden popup. Observe default-procedure ordering and modifiable WINDOWPOS.
#include "../editor/windows.h"
typedef struct {
    H window, after;
    int x, y, width, height;
    U flags;
} Position;
_Static_assert(sizeof(Position) == 40, "WINDOWPOS");
typedef struct {
    int x, y;
} Point;
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API int GetWindowRect(H, Rect *);
API int MapWindowPoints(H, H, Point *, U);
API int ClientToScreen(H, Point *);
API int ScreenToClient(H, Point *);
API int SetWindowPos(H, H, int, int, int, int, U);
API int MoveWindow(H, int, int, int, int, int);
API Word GetWindowLongPtrW(H, int);
API Word SetWindowLongPtrW(H, int, Word);
API int GetWindowLongW(H, int);
API int SetWindowLongW(H, int, int);
API H GetAncestor(H, U);
API H GetParent(H);
API int IsWindowVisible(H);
API int IsWindowEnabled(H);
static U output[96], used;
static void note(U v) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = v;
}
static U sequence, changed, moved, sized, changing, alter;
static Word proc(H h, U msg, Word w, Word l) {
    if (msg == 0x46) {
        Position *p = (Position *)l;
        if (p->window != h)
            ExitProcess(6);
        sequence = sequence * 10 + 1;
        changing = p->flags;
        if (alter == 1) {
            p->x -= 5;
            p->y += 2;
            p->width += 4;
        }
    } else if (msg == 0x83) {
        sequence = sequence * 10 + 2;
    } else if (msg == 0x47) {
        Position *p = (Position *)l;
        sequence = sequence * 10 + 3;
        changed = p->flags;
        if (alter == 2)
            return 0;
    } else if (msg == 3) {
        sequence = sequence * 10 + 4;
        moved = (U)l;
    } else if (msg == 5) {
        sequence = sequence * 10 + 5;
        sized = (U)l;
    }
    return DefWindowProcW(h, msg, w, l);
}
static void observe(H h) {
    Rect r;
    if (!GetWindowRect(h, &r))
        ExitProcess(2);
    note(sequence);
    note(changing);
    note(changed);
    note(moved);
    note(sized);
    note(r.x);
    note(r.y);
    note(r.right);
    note(r.bottom);
    if (!GetClientRect(h, &r))
        ExitProcess(3);
    note(r.right);
    note(r.bottom);
    sequence = changed = moved = sized = changing = 0;
}
void start(void) {
    static Class c;
    c.name = L"書斎";
    c.instance = GetModuleHandleW(0);
    c.proc = proc;
    if (!RegisterClassW(&c))
        ExitProcess(1);
    H h = CreateWindowExW(0, c.name, L"窓", 0x80000000, 31, 37, 128, 72, 0, 0, c.instance, 0);
    if (!h)
        ExitProcess(4);
    observe(h);
    note(!!IsWindowVisible(h));
    note(!!IsWindowEnabled(h));
    note(GetAncestor(h, 2) == h);
    note(GetAncestor(h, 3) == h);
    note(!GetParent(h));
    note((U)GetWindowLongPtrW(h, -16));
    note(GetWindowLongW(h, -20));
    note(GetWindowLongPtrW(h, -6) == (Word)c.instance);
    note(GetWindowLongPtrW(h, -4) == (Word)c.proc);
    note(!GetWindowLongPtrW(h, -12));
    SetLastError(29);
    note(!SetWindowLongPtrW(h, -21, 0x12340000abcdef01ULL));
    note(GetLastError());
    note(GetWindowLongPtrW(h, -21) == 0x12340000abcdef01ULL);
    note((U)GetWindowLongW(h, -21));
    note(SetWindowLongW(h, -21, 19));
    note((U)(GetWindowLongPtrW(h, -21) >> 32));
    Point p[2];
    p[0].x = -5;
    p[0].y = 8;
    p[1].x = 10;
    p[1].y = 11;
    note(MapWindowPoints(h, 0, p, 2));
    note(p[0].x);
    note(p[0].y);
    note(p[1].x);
    note(p[1].y);
    note(MapWindowPoints(0, h, p, 2));
    note(p[0].x);
    note(p[0].y);
    note(!!ClientToScreen(h, p));
    note(p[0].x);
    note(p[0].y);
    note(!!ScreenToClient(h, p));
    note(p[0].x);
    note(p[0].y);
    alter = 1;
    note(!!SetWindowPos(h, 0, 52, 29, 88, 67, 0x14));
    observe(h);
    alter = 0;
    note(!!SetWindowPos(h, 0, 17, 18, 0, 0, 0x15));
    observe(h);
    note(!!SetWindowPos(h, 0, 0, 0, 74, 55, 0x416));
    observe(h);
    alter = 2;
    note(!!MoveWindow(h, 12, 26, 87, 66, 0));
    observe(h);
    note(!!DestroyWindow(h));
    Rect r;
    SetLastError(29);
    note(!!GetWindowRect(h, &r));
    note(GetLastError());
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 2);
}
