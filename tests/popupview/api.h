#include "../msipkg/output.h"
typedef Q (*Proc)(Q, D, Q, Q);
typedef struct {
    D style;
    Proc proc;
    int classBytes, windowBytes;
    Q instance, icon, cursor, background;
    const W *menu, *name;
} WindowClass;
_Static_assert(sizeof(WindowClass) == 72, "64-bit WNDCLASSW");
API Q GetModuleHandleW(const W *);
API D GetLastError(void);
API void SetLastError(D);
API W RegisterClassW(const WindowClass *);
API Q CreateWindowExW(D, const W *, const W *, D, int, int, int, int, Q, Q, Q, void *);
API Q DefWindowProcW(Q, D, Q, Q);
API int DestroyWindow(Q);
API int EnumWindows(int (*)(Q, Q), Q);
API int EnumChildWindows(Q, int (*)(Q, Q), Q);
API Q SendMessageTimeoutW(Q, D, Q, Q, D, D, Q *);
enum { Probe = 0x8001, Zero = 0x8002, Mark = 0x43210 };
static Q create_popup(const W *name, Proc proc) {
    WindowClass cls = {0};
    cls.name = name;
    cls.instance = GetModuleHandleW(0);
    cls.proc = proc;
    CHECK(RegisterClassW(&cls), 1);
    Q hwnd = CreateWindowExW(0, name, L"列挙", 0x80000000, 20, 30, 61, 52, 0, 0, cls.instance, 0);
    CHECK(hwnd, 2);
    return hwnd;
}
