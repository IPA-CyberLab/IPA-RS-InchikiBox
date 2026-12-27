// Same input and result layout on both Windows ABIs. Each call returns
// 23 transformations of two independent 16-byte source vectors.
typedef unsigned U;
typedef unsigned char Byte;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
void transform(const Byte *in, Byte *out);

enum { Groups = 8 };
__declspec(align(16)) static Byte input[Groups][32];
__declspec(align(16)) static Byte output[Groups][23 * 16];

void start(void) {
    H in = GetStdHandle(-10), out = GetStdHandle(-11);
    U used = 0, n;
    while (used < sizeof input) {
        if (!ReadFile(in, (Byte *)input + used, sizeof input - used, &n, 0) || !n ||
            n > sizeof input - used)
            ExitProcess(1);
        used += n;
    }
    for (U i = 0; i < Groups; i++)
        transform(input[i], output[i]);
    used = 0;
    while (used < sizeof output) {
        if (!WriteFile(out, (const Byte *)output + used, sizeof output - used, &n, 0) || !n ||
            n > sizeof output - used)
            ExitProcess(2);
        used += n;
    }
    ExitProcess(0);
}
