typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef void *H;
typedef struct {
    U size;
    int width, height;
    W planes, bits;
    U compression, bytes, x, y, used, important;
} Header;
typedef struct {
    int type, width, height, row;
    W planes, bits;
    void *data;
    Header info;
    U fields[3];
    H section;
    U off;
} Description;
typedef struct {
    H base, allocation;
    U initial;
    Q size;
    U state, protect, type;
} Region;
typedef struct {
    int x, y, right, bottom;
} Rect;
typedef struct {
    U style, color;
    Q hatch;
} Brush;
_Static_assert(sizeof(Header) == 40 && sizeof(Description) == 104 && sizeof(Region) == 48,
               "Windows 64");
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
API Q VirtualQuery(const void *, Region *, Q);
API U GetLastError(void);
API void SetLastError(U);
API H CreateCompatibleDC(H);
API H CreateCompatibleBitmap(H, int, int);
API H CreateDIBSection(H, const Header *, U, void **, H, U);
API H GetCurrentObject(H, U);
API H GetStockObject(int);
API U GetObjectType(H);
API int GetObjectW(H, int, void *);
API H SelectObject(H, H);
API int DeleteObject(H);
API int DeleteDC(H);
API H CreateSolidBrush(U);
API int FillRect(H, const Rect *, H);
API int PatBlt(H, int, int, int, int, U);
API int BitBlt(H, int, int, int, int, H, int, int, U);
API U GetPixel(H, int, int);
API U SetPixel(H, int, int, U);
API int SetPixelV(H, int, int, U);
API int GetClipBox(H, Rect *);
API int PtVisible(H, int, int);
API U GdiGetBatchLimit(void);
API U GdiSetBatchLimit(U);
API int GdiFlush(void);
enum { Copy = 0xcc0020, Xor = 0x660046, Pattern = 0xf00021, Invert = 0x550009 };
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
