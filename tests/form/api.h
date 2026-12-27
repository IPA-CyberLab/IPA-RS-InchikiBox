// All UI elements apart from the painted header and separators are
// predefined Windows controls. This program needs neither an SDK nor CRT.
#include "../editor/windows.h"
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    unsigned char reserved[32];
} Paint;
typedef struct {
    Word channel;
    U length;
    const W *text;
} Envelope;
_Static_assert(sizeof(Paint) == 72 && sizeof(Envelope) == 24, "LLP64 USER structures");
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API H FindWindowW(const W *, const W *);
API H GetFocus(void);
API H SetFocus(H);
API H GetDlgItem(H, int);
API Word SendMessageW(H, U, Word, Word);
API int SetForegroundWindow(H);
API int SetWindowTextW(H, const W *);
API U GetDlgItemTextW(H, int, W *, int);
API int SetDlgItemTextW(H, int, const W *);
API int CheckDlgButton(H, int, U);
API int CheckRadioButton(H, int, int, int);
API U IsDlgButtonChecked(H, int);
API U GetDlgItemInt(H, int, int *, int);
API int SetDlgItemInt(H, int, U, int);
API H GetNextDlgTabItem(H, H, int);
API H GetNextDlgGroupItem(H, H, int);
API short GetKeyState(int);
API U GetLastError(void);
#define CHECK(test, n)                                                                             \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
#ifdef _M_ARM64
#define HERE L"大阪店"
#define OTHER L"東京店"
#define ARCH L"ARM64"
enum { Origin = 528, Ink = 0x523348, Accent = 0xffb28c };
#else
#define HERE L"東京店"
#define OTHER L"大阪店"
#define ARCH L"x64"
enum { Origin = 32, Ink = 0x183b52, Accent = 0x90e2c9 };
#endif
#define LOCAL L"注文票 " HERE
#define PEER L"注文票 " OTHER
#define PATH HERE L"注文票.txt"
enum {
    Product = 10,
    Quantity,
    Collect,
    Deliver,
    Urgent,
    Kana,
    Copy,
    Paste,
    Undo,
    Save,
    Send,
    Status,
    Result,
    NameLabel,
    CountLabel,
    Group = 0x20000,
    Tab = 0x10000,
    AutoRadio = 9,
    AutoCheck = 3,
    Select = 0xb1,
    LimitText = 0xc5,
    SetMargins = 0xd3,
    Click = 0xf5,
    Channel = 0x504f,
    Limit = 18,
    Header = 10
};
