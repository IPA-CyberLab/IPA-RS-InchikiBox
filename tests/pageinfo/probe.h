// Independent, read-only code page and character traversal measurements.
// Both Windows runners use explicit page numbers on the same inputs.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned char B;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, void *);
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API void SetLastError(U);
API U GetACP(void);
API U GetOEMCP(void);
API int IsValidCodePage(U);
API int GetCPInfo(U, H);
API int GetCPInfoExW(U, U, H);
API int GetCPInfoExA(U, U, H);
API int IsDBCSLeadByte(B);
API int IsDBCSLeadByteEx(U, B);
API const char *CharNextA(const char *);
API const char *CharNextExA(W, const char *, U);
API const char *CharPrevA(const char *, const char *);
API const char *CharPrevExA(W, const char *, const char *, U);
API const W *CharNextW(const W *);
API const W *CharPrevW(const W *, const W *);
API int MultiByteToWideChar(U, U, const char *, int, W *, int);
API int WideCharToMultiByte(U, U, const W *, int, char *, int, const char *, int *);
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
#define CHECK(t, n)                                                                                \
    do {                                                                                           \
        if (!(t))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define MARK 0x12345678u
static U output[96], used;
static union {
    U x[140];
    W w[280];
    B b[560];
} data;
static void note(U v) {
    CHECK(used < 95, 100);
    output[used++] = v;
}
static void reset(void) {
    for (U i = 0; i < COUNT(data.x); i++)
        data.x[i] = 0x55555555;
    SetLastError(MARK);
}
static __declspec(noreturn) void done(void) {
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 101);
}
