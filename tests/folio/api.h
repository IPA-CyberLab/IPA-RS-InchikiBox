// Public 64-bit Windows layouts shared by the two application builds.
#include "../editor/windows.h"
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    unsigned char reserved[32];
} Paint;
typedef struct {
    U attributes, times[6], high, size, reserved[2];
    W name[260], alternate[14];
} Entry;
typedef struct {
    int x, y;
} Size;
_Static_assert(sizeof(Paint) == 72 && sizeof(Entry) == 592, "Windows records");
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int InvalidateRect(H, const Rect *, int);
API int UpdateWindow(H);
API H SetCapture(H);
API H GetCapture(void);
API int ReleaseCapture(void);
API H FindWindowW(const W *, const W *);
API int GetTextExtentPoint32W(H, const W *, int, Size *);
API int GetClipBox(H, Rect *);
API int PtVisible(H, int, int);
API U GetLastError(void);
API int CreateDirectoryW(const W *, H);
API int SetCurrentDirectoryW(const W *);
API int GetFileSizeEx(H, Word *);
API int SetFilePointerEx(H, Word, Word *, U);
API int SetEndOfFile(H);
API H FindFirstFileW(const W *, Entry *);
API int FindNextFileW(H, Entry *);
API int FindClose(H);
API H GlobalFree(H);
API Word GlobalSize(H);
#define CHECK(test, code)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
#if defined(_M_ARM64)
#define SELF L"文机 ARM64"
#define OTHER L"文机 x64"
#define MACHINE L"ARM64"
#else
#define SELF L"文机 x64"
#define OTHER L"文机 ARM64"
#define MACHINE L"x64"
#endif
enum { Refresh = 0x8001, MaxChars = 960, Margin = 166, Top = 94, Pitch = 21 };
#ifdef PANELS
enum { Page = 5, Rows = 7, WindowHeight = 300 };
#else
enum { Page = 8, Rows = 11, WindowHeight = 384 };
#endif
enum { ToolbarY = WindowHeight - 41 };
static H window;
static const W *status;
static U minimum(U a, U b) {
    return a < b ? a : b;
}
static U maximum(U a, U b) {
    return a > b ? a : b;
}
