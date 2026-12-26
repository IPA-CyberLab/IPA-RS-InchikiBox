// Volatile inputs ensure actual guest arithmetic. No host or CRT math calls.
typedef unsigned U;
typedef unsigned long long Q;
typedef union {
    Q u;
    double d;
} Wide;
typedef union {
    U u;
    float f;
} Narrow;
typedef void *H;
int _fltused;
#define API __declspec(dllimport)
API void *GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
static volatile double x = 1.5, y = 7.25, z = 0.0;
static volatile float p = 1.25f, q = 9.0f;
static volatile int integer = -16777217;
static volatile long long big = 9007199254740995ll;
static volatile Wide tiny = {.u = 1};
static volatile Narrow least = {.u = 1};
static Q words[8];
static Q bits(double value) {
    return ((Wide){.d = value}).u;
}
static U split(float value) {
    return ((Narrow){.f = value}).u;
}
static Q join(U low, U high) {
    return low | ((Q)high << 32);
}
static __declspec(noinline) double calculate(double a, double b, int k, double c, double d) {
    return (a * b + k) / (d - c);
}
void start(void) {
    words[0] = bits(calculate(x, y, integer, x, y));
    words[1] = bits((x - y) * (x + y));
    words[2] = bits(x / y);
    words[3] = join(split(p * q + p), split((q - p) / q));
    words[4] = join(split((float)integer), split((float)(y / x)));
    words[5] = bits((double)big);
    words[6] = join((U)(int)(x - y), (U)(int)(q * p));
    words[7] = join((U)bits(tiny.d + tiny.d), split(least.f + least.f));
    if (!(x < y && x != z && q > p && x >= p) || bits(x / z) != 0x7ff0000000000000ull)
        ExitProcess(1);
    double nan = z / z;
    if (nan == nan || nan < x || nan > z || !(nan != x))
        ExitProcess(2);
    U count;
    if (!WriteFile(GetStdHandle(-11), words, sizeof words, &count, 0) || count != sizeof words)
        ExitProcess(3);
    ExitProcess(0);
}
