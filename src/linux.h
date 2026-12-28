typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long u64;
_Static_assert(sizeof(u64) == 8 && sizeof(u32) == 4 && sizeof(u16) == 2, "LP64");
#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error little-endian Linux only
#endif
// Sixth syscall argument is always zero (including mmap file offset).
#if defined(__x86_64__)
enum {
    Read = 0,
    Write = 1,
    OpenAt = 257,
    Close = 3,
    Exit = 60,
    Pipe2 = 293,
    Clone = 56,
    Wait4 = 61,
    Prctl = 157,
    StatFd = 5,
    Socket = 41,
    GetSockOpt = 55,
    Audit = 0xc000003e,
    Limit = 302,
    Map = 9,
    UnmapHost = 11,
    Clock = 228,
    Poll = 271
};
static long sys(long n, long a, long b, long c, long d, long e) {
    register long r10 asm("r10") = d, r8 asm("r8") = e, r9 asm("r9") = 0;
    asm volatile("syscall"
                 : "+a"(n)
                 : "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8), "r"(r9)
                 : "rcx", "r11", "memory");
    return n;
}
asm(".global _start\n_start: mov %rsp,%rdi; call boot; ud2");
#elif defined(__aarch64__)
enum {
    Read = 63,
    Write = 64,
    OpenAt = 56,
    Close = 57,
    Exit = 93,
    Pipe2 = 59,
    Clone = 220,
    Wait4 = 260,
    Prctl = 167,
    StatFd = 80,
    Socket = 198,
    GetSockOpt = 209,
    Audit = 0xc00000b7,
    Limit = 261,
    Map = 222,
    UnmapHost = 215,
    Clock = 113,
    Poll = 73
};
static long sys(long n, long a, long b, long c, long d, long e) {
    register long x8 asm("x8") = n, x0 asm("x0") = a, x1 asm("x1") = b, x2 asm("x2") = c,
                     x3 asm("x3") = d, x4 asm("x4") = e, x5 asm("x5") = 0;
    asm volatile("svc 0"
                 : "+r"(x0)
                 : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
                 : "memory", "cc");
    return x0;
}
asm(".global _start\n_start: mov x0,sp; bl boot; brk 0");
#else
#error unsupported host
#endif
#define call(n, a, b, c) sys(n, (long)(a), (long)(b), (long)(c), 0, 0)
static _Noreturn void quit(int status) {
    call(Exit, status, 0, 0);
    __builtin_trap();
}
