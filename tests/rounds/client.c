// Exercise guest-controlled rounding across a thread switch and a VEH.
// Vector results are the actual lane bits, including a non-exact addition.
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
typedef struct {
    U *record, *context;
} Info;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API H CreateThread(void *, Q, U (*)(void *), void *, U, U *);
API U WaitForSingleObject(H, U);
API void Sleep(U);
API int CloseHandle(H);
API H AddVectoredExceptionHandler(U, long (*)(Info *));
API U RemoveVectoredExceptionHandler(H);
API void RaiseException(U, U, U, const Q *);
int _fltused;
typedef float Vec __attribute__((vector_size(16)));
typedef double Pair __attribute__((vector_size(16)));
typedef int Ints __attribute__((vector_size(16)));
static volatile Vec a = {1.f, -1.f, 12.75f, 19.875f};
static volatile Vec b = {0x1p-24f, -0x1p-24f, 7.5f, -3.5f};
static volatile Pair p = {3.75, -2.125};
static volatile Pair q = {4.25, 3.5};
static struct {
    U mode[4];
    Vec sum;
    Ints rounded;
    Pair result;
} volatile data;
#ifdef __aarch64__
enum { Down = 2, Up = 1, Shift = 22, Index = 784 / 4, Default = 0 };
static U get(void) {
    Q x;
    __asm__ volatile("mrs %0,fpcr" : "=r"(x)::"memory");
    return x;
}
static void set(U value) {
    __asm__ volatile("msr fpcr,%0" ::"r"((Q)value) : "memory");
}
#else
enum { Down = 1, Up = 2, Shift = 13, Index = 52 / 4, Default = 0x1f80 };
static U get(void) {
    U x;
    __asm__ volatile("stmxcsr %0" : "=m"(x)::"memory");
    return x;
}
static void set(U value) {
    __asm__ volatile("ldmxcsr %0" ::"m"(value) : "memory");
}
#endif
static U mode(U x) {
    return (x >> Shift) & 3;
}
static U work(void *unused) {
    (void)unused;
    data.mode[1] = mode(get());
    set(Default | (Down << Shift));
    Sleep(0);
    data.mode[1] |= mode(get()) << 8;
    data.sum = a + b;
    return 0;
}
static long resume(Info *info) {
    if (*info->record != 0xe1234056u)
        return 0;
    data.mode[2] |= mode(info->context[Index]) << 8;
    info->context[Index] = Default | (3 << Shift);
#ifndef __aarch64__
    info->context[280 / 4] = info->context[Index];
#endif
    return -1;
}
void start(void) {
    data.mode[0] = mode(get());
    set(Default | (Up << Shift));
    H h = CreateThread(0, 0, work, 0, 0, 0);
    if (!h || WaitForSingleObject(h, 4000) || !CloseHandle(h))
        ExitProcess(1);
    data.mode[2] = mode(get());
    H handler = AddVectoredExceptionHandler(1, resume);
    if (!handler)
        ExitProcess(2);
    RaiseException(0xe1234056u, 0, 0, 0);
    data.mode[3] = mode(get());
    if (!RemoveVectoredExceptionHandler(handler))
        ExitProcess(3);
    set(Default);
    data.rounded = __builtin_convertvector(a * b, Ints);
    data.result = (p * q + p) / q;
    U count;
    if (!WriteFile(GetStdHandle(-11), (const void *)&data, sizeof data, &count, 0) || count != 64)
        ExitProcess(4);
    ExitProcess(0);
}
