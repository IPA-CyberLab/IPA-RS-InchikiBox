// One translation unit per image. Satisfy the compiler marker locally.
int _fltused;
typedef unsigned int U;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
static void mark(char value) {
    U n;
    if (!WriteFile(GetStdHandle(-11), &value, 1, &n, 0) || n != 1)
        ExitProcess(99);
}
