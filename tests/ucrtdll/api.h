// Win64 ABI, including a 16-bit wchar_t and 64-bit size_t. The record
// contains no raw addresses and never uses CRT startup or output.
typedef unsigned char Byte;
typedef unsigned short W;
typedef unsigned int D;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define CHECK(expr, n)                                                                             \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API H GetStdHandle(D);
API int WriteFile(H, const void *, D, D *, H);
API H LoadLibraryW(const W *);
API int FreeLibrary(H);
API H GetProcAddress(H, const char *);
static D values[96], cursor;
static void note(D x) {
    CHECK(cursor < 95, 97);
    values[cursor++] = x;
}
static void finish(void) {
    D n = 0;
    values[95] = cursor;
    CHECK(WriteFile(GetStdHandle(-11), values, sizeof values, &n, 0) && n == sizeof values, 98);
    ExitProcess(0);
}
