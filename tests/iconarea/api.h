// Application-owned Win64 declarations. Both PEs use the full desktop layout.
#include "../editor/windows.h"
typedef unsigned char B;
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    B reserved[32];
} Paint;
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API int InvalidateRect(H, const Rect *, int);
API int SetForegroundWindow(H);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API U GetLastError(void);
API H CreateIcon(H, int, int, B, B, const B *, const B *);
API int DestroyIcon(H);
typedef struct {
    U bytes;
    H window;
    U id, fields, callback;
    H icon;
} Header;
#define DEFINE_ICON_DATA(name, unit)                                                               \
    typedef struct {                                                                               \
        Header head;                                                                               \
        unit tip[128];                                                                             \
        U state, stateMask;                                                                        \
        unit info[256];                                                                            \
        U version;                                                                                 \
        unit title[64];                                                                            \
        U flags, guid[4];                                                                          \
        H balloon;                                                                                 \
    } name
DEFINE_ICON_DATA(ItemW, W);
DEFINE_ICON_DATA(ItemA, B);
typedef struct {
    U bytes;
    H window;
    U id, guid[4];
} Identity;
_Static_assert(sizeof(ItemW) == 976 && __builtin_offsetof(ItemW, version) == 816,
               "NOTIFYICONDATAW");
_Static_assert(sizeof(ItemA) == 528 && __builtin_offsetof(ItemA, version) == 432,
               "NOTIFYICONDATAA");
_Static_assert(sizeof(Identity) == 40 && __builtin_offsetof(Identity, guid) == 20,
               "NOTIFYICONIDENTIFIER");
API int Shell_NotifyIconA(U, const ItemA *);
API int Shell_NotifyIconW(U, const ItemW *);
API int Shell_NotifyIconGetRect(const Identity *, Rect *);
#define CHECK(v, n)                                                                                \
    do {                                                                                           \
        if (!(v))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
