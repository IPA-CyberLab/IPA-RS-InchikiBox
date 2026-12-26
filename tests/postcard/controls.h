// The application needs no SDK headers or CRT.
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    unsigned char reserved[32];
} Paint;
typedef struct {
    int x, y;
} Size;
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int InvalidateRect(H, const Rect *, int);
API int UpdateWindow(H);
API H SetCapture(H);
API H GetCapture(void);
API int ReleaseCapture(void);
API H FindWindowW(const W *, const W *);
API int GetTextExtentPoint32W(H, const W *, int, Size *);
#define CHECK(test, n)                                                                             \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
static H window;
static U minimum(U a, U b) {
    return a < b ? a : b;
}
#ifdef _M_ARM64
#define MACHINE L"ARM64"
#else
#define MACHINE L"x64"
#endif
API H GetParent(H);
API H GetDlgItem(H, int);
API int GetDlgCtrlID(H);
API H SetFocus(H);
API H GetFocus(void);
API int SetForegroundWindow(H);
API H GetForegroundWindow(void);
API Word SendMessageW(H, U, Word, Word);
API U GetMessagePos(void);
API int ClientToScreen(H, Size *);
API H WindowFromPoint(Size);
typedef struct {
    Word channel;
    U length;
    const W *text;
} Envelope;
_Static_assert(sizeof(Envelope) == 24, "COPYDATASTRUCT");
enum { Limit = 22, Channel = 31873, Compose = 10, Text = 11, Clear = 21, Mode, Send, Receive };
static H instance;
static int closing;
static const W ChildName[] = L"ことづて 子";
#ifdef _M_ARM64
#define LOCAL L"ことづて ARM64"
#define REMOTE L"ことづて x64"
#define Destination L"x64"
enum { Origin = 528, Accent = 0x884934, Navy = 0x542f2b, Wash = 0xf8e5d8, Soft = 0xf6c7a7 };
#else
#define LOCAL L"ことづて x64"
#define REMOTE L"ことづて ARM64"
#define Destination L"ARM64"
enum { Origin = 32, Accent = 0x12665b, Navy = 0x153f43, Wash = 0xd8f1e8, Soft = 0xa8e6d5 };
#endif
