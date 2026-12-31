#include "../editor/windows.h"
typedef struct {
    U bytes, flags;
    H active, focus, capture, menu, move, caret;
    Rect rect;
} Info;
typedef struct {
    int x, y;
} Point;
_Static_assert(sizeof(Info) == 72 && sizeof(Point) == 8, "USER32 ABI");
API U GetCurrentThreadId(void);
API int GetGUIThreadInfo(U, Info *);
API int GetCaretPos(Point *);
API int CreateCaret(H, H, int, int);
API int SetCaretPos(int, int);
API int DestroyCaret(void);
API int ShowCaret(H);
API int HideCaret(H);
API U GetCaretBlinkTime(void);
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
static H popup(int x, int y) {
    Class c = {0, DefWindowProcW, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"InchikiCaret"};
    CHECK(RegisterClassW(&c), 2);
    H h = CreateWindowExW(0, c.name, c.name, 0x80000000, x, y, 80, 44, 0, 0, c.instance, 0);
    CHECK(h, 3);
    return h;
}
