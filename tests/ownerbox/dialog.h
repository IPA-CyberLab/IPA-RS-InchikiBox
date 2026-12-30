// Win64 declarations shared by the two owned-dialog test programs.
#include "../ucrtdll/api.h"
typedef Q (*Proc)(H, D, Q, Q);
typedef struct {
    D flags;
    Proc proc;
    int cb_class, cb_window;
    H instance, icon, cursor, brush;
    const W *menu, *name;
} Class;
typedef struct {
    D style, extended;
    W count, x, y, width, height, menu, klass, title[8];
} Template;
_Static_assert(sizeof(Class) == 72 && __builtin_offsetof(Template, title) == 22, "Win64 layout");
API const W *GetCommandLineW(void);
API H GetModuleHandleW(const W *);
API W RegisterClassW(const Class *);
API H CreateWindowExW(D, const W *, const W *, D, int, int, int, int, H, H, H, H);
API Q DefWindowProcW(H, D, Q, Q);
API int DestroyWindow(H);
API int UpdateWindow(H);
API H GetActiveWindow(void);
API H GetFocus(void);
API H SetFocus(H);
API H GetDlgItem(H, int);
API H GetWindow(H, D);
API H GetParent(H);
API H GetAncestor(H, D);
API H GetLastActivePopup(H);
API Q GetWindowLongPtrW(H, int);
API int GetWindowTextW(H, W *, int);
API int IsWindow(H);
API int IsWindowEnabled(H);
API int IsWindowVisible(H);
API int PostMessageW(H, D, Q, Q);
API Q SendMessageW(H, D, Q, Q);
API Q SetTimer(H, Q, D, void (*)(H, D, Q, D));
API int KillTimer(H, Q);
API int MessageBoxW(H, const W *, const W *, D);
API Q DialogBoxIndirectParamW(H, const Template *, H, Proc, Q);
API int EndDialog(H, Q);
