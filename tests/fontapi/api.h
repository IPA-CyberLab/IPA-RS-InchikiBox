// LOGFONTA and LOGFONTW have the same 28-byte prefix on both PE32+ ABIs.
typedef unsigned U;
typedef unsigned long long Word;
typedef unsigned short W;
typedef unsigned char Byte;
typedef void *H;
typedef struct {
    int height, width, angle, orientation, weight;
    Byte italic, underline, strike, charset, output, clip, quality, pitch;
} Prefix;
typedef struct {
    Prefix p;
    char name[32];
} AnsiFont;
typedef struct {
    Prefix p;
    W name[32];
} WideFont;
typedef struct {
    int x, y;
} Point;
_Static_assert(sizeof(Prefix) == 28 && sizeof(AnsiFont) == 60 && sizeof(WideFont) == 92,
               "font ABI");
#define API __declspec(dllimport)
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API __declspec(noreturn) void ExitProcess(U);
API int WriteFile(H, const void *, U, U *, H);
API H GetStdHandle(U);
API H CreateCompatibleDC(H);
API int DeleteDC(H);
API H CreateFontIndirectW(const WideFont *);
API H CreateFontIndirectA(const AnsiFont *);
API H CreateFontW(int, int, int, int, int, U, U, U, U, U, U, U, U, const W *);
API H CreateFontA(int, int, int, int, int, U, U, U, U, U, U, U, U, const char *);
API H SelectObject(H, H);
API H GetStockObject(int);
API H GetCurrentObject(H, U);
API U GetObjectType(H);
API int GetObjectW(H, int, void *);
API int GetObjectA(H, int, void *);
API int GetTextFaceW(H, int, W *);
API int GetTextFaceA(H, int, char *);
API int GetTextMetricsW(H, void *);
API int GetTextMetricsA(H, void *);
API int GetTextExtentPoint32W(H, const W *, int, Point *);
API int GetTextExtentPoint32A(H, const char *, int, Point *);
API int DeleteObject(H);
