// Write one byte per callback so the native and interpreted runs can be
// compared without looking at private loader data structures.
typedef unsigned long D;
typedef void *H;
typedef D (*Proc)(D);
#define API __declspec(dllimport)
API int WriteFile(H, const void *, D, D *, void *);
API H GetStdHandle(D);
API __declspec(noreturn) void ExitProcess(D);
#define CHECK(t, n)                                                                                \
    do {                                                                                           \
        if (!(t))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static void mark(char c) {
    D n = 0;
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &n, 0) && n == 1, 90);
}
#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
__declspec(allocate(".tls")) unsigned char first;
__declspec(thread) volatile D value = INITIAL;
__declspec(allocate(".tls$ZZZ")) unsigned char end;
D _tls_index;
static void notice(H base, D why, H reserved) {
    (void)base;
    (void)reserved;
    mark(MARKS[why]);
    if ((why == 1 || why == 2) && value == INITIAL)
        value++;
}
typedef void (*Callback)(H, D, H);
static Callback const callbacks[] = {notice, 0};
const struct {
    void *begin, *end, *index;
    Callback const *list;
    D zero_fill, flags;
} _tls_used = {&first, &end, &_tls_index, callbacks, 0, 0};
