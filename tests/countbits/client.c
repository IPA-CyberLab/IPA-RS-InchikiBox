// Produce a compact binary report for sixteen little-endian integers.
typedef unsigned char B;
typedef unsigned short S;
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);

typedef struct {
    B set64, first64, last64, set32, first32, last32, first16, last16;
    Q bytes64, bits64;
    U bytes32, bits32;
} Report;
_Static_assert(sizeof(Report) == 32, "report layout");
static Q input[16];
static Report results[16];
static void describe(Report *r, Q x) {
    U y = x;
    S z = y;
    r->set64 = __builtin_popcountll(x);
    r->first64 = x ? __builtin_clzll(x) : 64;
    r->last64 = x ? __builtin_ctzll(x) : 64;
    r->set32 = __builtin_popcount(y);
    r->first32 = y ? __builtin_clz(y) : 32;
    r->last32 = y ? __builtin_ctz(y) : 32;
    r->first16 = z ? __builtin_clz(z) - 16 : 16;
    r->last16 = z ? __builtin_ctz(z) : 16;
    r->bytes64 = __builtin_bswap64(x);
    r->bits64 = __builtin_bitreverse64(x);
    r->bytes32 = __builtin_bswap32(y);
    r->bits32 = __builtin_bitreverse32(y);
}
void start(void) {
    H in = GetStdHandle(-10), out = GetStdHandle(-11);
    U done = 0;
    while (done < sizeof input) {
        U part;
        if (!ReadFile(in, (B *)input + done, sizeof input - done, &part, 0) || !part)
            ExitProcess(1);
        done += part;
    }
    for (U i = 0; i < 16; i++)
        describe(&results[i], input[i]);
    done = 0;
    while (done < sizeof results) {
        U part;
        if (!WriteFile(out, (B *)results + done, sizeof results - done, &part, 0) || !part)
            ExitProcess(2);
        done += part;
    }
    ExitProcess(0);
}
