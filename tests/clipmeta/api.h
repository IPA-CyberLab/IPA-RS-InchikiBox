// Run on a disposable desktop only. Empty first, publish only our data
// and verify the owner after every reopen before examining format data.
#include "../clipdict/api.h"
typedef Q (*Proc)(H, D, Q, Q);
typedef struct {
    D flags;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, brush;
    const W *menu, *name;
} Class;
API H GetModuleHandleW(const W *);
API W RegisterClassW(const Class *);
API H CreateWindowExW(D, const W *, const W *, D, int, int, int, int, H, H, H, H);
API Q DefWindowProcW(H, D, Q, Q);
API int DestroyWindow(H);
API H GlobalAlloc(D, Q);
API H GlobalLock(H);
API int GlobalUnlock(H);
API Q GlobalSize(H);
API int OpenClipboard(H);
API int EmptyClipboard(void);
API int CloseClipboard(void);
API H GetClipboardOwner(void);
API H GetOpenClipboardWindow(void);
API H SetClipboardData(D, H);
API H GetClipboardData(D);
API int CountClipboardFormats(void);
API D EnumClipboardFormats(D);
API int GetPriorityClipboardFormat(const D *, int);
API int GetUpdatedClipboardFormats(D *, D, D *);
API int IsClipboardFormatAvailable(D);
API D GetClipboardSequenceNumber(void);
static H window;
static Q procedure(H w, D msg, Q a, Q b) {
    return DefWindowProcW(w, msg, a, b);
}
static void begin(void) {
    Class wc = {0};
    wc.name = L"IBClipboardTest";
    wc.proc = procedure;
    wc.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&wc), 1);
    window = CreateWindowExW(0, wc.name, L"転送", 0x80000000, 0, 0, 120, 80, 0, 0, wc.instance, 0);
    CHECK(window, 2);
    CHECK(OpenClipboard(window), 20);
    CHECK(EmptyClipboard(), 21);
}
static inline void reopen(H who) {
    CHECK(CloseClipboard(), 3);
    CHECK(OpenClipboard(who), 20);
    CHECK(GetClipboardOwner() == window, 20);
}
static H put(D fmt, const void *p, D n) {
    H block = GlobalAlloc(0x42, n);
    Byte *dst = GlobalLock(block);
    CHECK(dst, 4);
    for (D i = 0; i < n; i++)
        dst[i] = ((const Byte *)p)[i];
    GlobalUnlock(block);
    CHECK(SetClipboardData(fmt, block) == block, 5);
    return block;
}
static void done(void) {
    CHECK(EmptyClipboard() && CloseClipboard() && DestroyWindow(window), 6);
    finish();
}
