// Deliberate termination only inside an offline test worker. No runtime
// reference request is issued against a real Windows error reporter.
typedef unsigned long D;
typedef unsigned long long Q;
typedef int (*Filter)(void *);
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API int IsProcessorFeaturePresent(D);
API unsigned short *GetCommandLineW(void);
API Filter SetUnhandledExceptionFilter(Filter);
API void *AddVectoredExceptionHandler(D, Filter);
API int UnhandledExceptionFilter(void *);
static int unexpected(void *p) {
    ExitProcess(p ? 41 : 42);
}
typedef struct {
    D code, flags;
    Q next, pc;
    D count, padding;
    Q info[15];
} Record;
static Record record;
__declspec(align(16)) static unsigned char context[2048];
static void issue(D value) {
#ifdef __aarch64__
    __asm__ volatile("mov w0, %w0\n\tbrk #0xf003" : : "r"(value) : "x0", "memory");
#else
    __asm__ volatile("int $0x29" : : "c"(value) : "memory");
#endif
    ExitProcess(43);
}
void start(void) {
    unsigned short *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        ++n;
    D mode = n ? cmd[n - 1] : 0;
    if (mode == '+' || mode == '-') {
        record.code = 0xc0000409;
        record.flags = 1;
        record.count = mode == '+' ? 2 : 0;
        record.info[0] = 7;
        record.info[1] = 0x12345678;
        void *data[2] = {&record, context};
        UnhandledExceptionFilter(data);
        ExitProcess(44);
    }
    if (!IsProcessorFeaturePresent(23) || !AddVectoredExceptionHandler(1, unexpected))
        ExitProcess(45);
    SetUnhandledExceptionFilter(unexpected);
    issue(mode == '!' ? 0x12345678 : 5);
}
