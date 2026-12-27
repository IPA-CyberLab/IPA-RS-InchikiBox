// These notes are regular freestanding Win64 programs. The only shared
// names are the normal window class, window titles and the shutdown event.
#include "../form/api.h"
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API int FlushFileBuffers(H);
API int MoveFileExW(const W *, const W *, U);
API int GetFileSizeEx(H, Word *);
API H GetForegroundWindow(void);
API int GetWindowInfo(H, void *);
API int GetWindowPlacement(H, void *);
API int SetWindowPlacement(H, const void *);
API int InvalidateRect(H, const Rect *, int);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);

enum {
    Rows = 4,
    Sheets = 4,
    Letters = 11,
    EditBase = 400,
    Arrange = 0x8001,
    SheetWidth = 236,
    SheetHeight = 328,
    Top = 28,
    StackX = 394,
    Signature = 0x314e4249
};
typedef struct {
    U format, marked;
    W lines[Rows][Letters + 1];
} Note;
typedef struct {
    U length, flags, show;
    int minX, minY, maxX, maxY;
    Rect normal;
} Place;
typedef struct {
    U length;
    Rect outer, inside;
    U style, extended, status, borderX, borderY;
    W atom, version;
} Info;
_Static_assert(sizeof(Note) == 104 && sizeof(Place) == 44 && sizeof(Info) == 60, "Win64 layouts");
static const W *const topics[Sheets] = {L"買い物", L"連絡", L"予定", L"覚え書き"};
static const W class_name[] = L"机の付箋";
static W path[] = L"付箋０.dat", draft[] = L"付箋０.tmp";
static H sheet, fields[Rows], closing;
static U index, row, marked, stacked, active, live;
static const W *status;
static U length(const W *s) {
    U n = 0;
    while (s[n])
        n++;
    return n;
}
static void refresh(void) {
    CHECK(InvalidateRect(sheet, 0, 0) && UpdateWindow(sheet), 41);
}
static int x_at(U mode) {
    return mode ? StackX : 16 + 252 * (int)index;
}
