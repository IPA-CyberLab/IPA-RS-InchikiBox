// Compare one 64-bit Windows personality per guest. Processor counts and
// addresses vary per Windows machine. Compare documented relationships.
typedef unsigned short W;
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
typedef struct {
    W arch, reserved;
    U page;
    Q bottom, top, mask;
    U count, type, granularity;
    W level, rev;
} System;
typedef struct {
    W group;
    unsigned char index, reserved;
} Number;
typedef struct {
    W machine, reserved;
    U attributes;
} Machine;
typedef struct {
    U status;
    Q *peb;
    Q affinity;
    U priority;
    Q pid, parent;
} Basic;
_Static_assert(sizeof(System) == 48 && sizeof(Number) == 4 && sizeof(Machine) == 8 &&
                   sizeof(Basic) == 48,
               "LLP64");
#define API __declspec(dllimport)
API H GetCurrentProcess(void);
API H GetCurrentThread(void);
API U GetCurrentProcessId(void);
API U GetCurrentThreadId(void);
API U GetProcessIdOfThread(H);
API U GetThreadId(H);
API int GetExitCodeThread(H, U *);
API void GetCurrentThreadStackLimits(Q *, Q *);
API H GetModuleHandleW(const W *);
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
API void GetSystemInfo(System *);
API void GetNativeSystemInfo(System *);
API U GetCurrentProcessorNumber(void);
API void GetCurrentProcessorNumberEx(Number *);
API U GetActiveProcessorCount(W);
API U GetMaximumProcessorCount(W);
API W GetActiveProcessorGroupCount(void);
API W GetMaximumProcessorGroupCount(void);
API int GetProcessAffinityMask(H, Q *, Q *);
API int GetProcessInformation(H, U, H, U);
API int IsWow64Process(H, int *);
API int IsWow64Process2(H, W *, W *);
API U GetMachineTypeAttributes(W, U *);
API U NtQueryInformationProcess(H, U, H, U, U *);
static U output[96], used;
static void note(U x) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = x;
}
static void processor(H self) {
    System s, n;
    GetSystemInfo(&s);
    GetNativeSystemInfo(&n);
    note(s.arch);
    note(s.page);
    note(s.granularity);
    note(s.bottom);
    note(s.top > 0xffffffffu && (s.top & 65535) == 65535);
    note(s.type);
    note(s.count > 0 && s.count <= 64);
    note(n.arch);
    note(n.page == s.page && n.granularity == s.granularity);
    note(n.top == s.top && n.bottom == s.bottom);
    note(n.type == s.type && n.level == s.level && n.rev == s.rev);
    note(s.count == n.count && s.mask == n.mask);
    Number current;
    GetCurrentProcessorNumberEx(&current);
    note(current.group < GetActiveProcessorGroupCount());
    note(current.index < GetActiveProcessorCount(current.group));
    note(GetCurrentProcessorNumber() < s.count);
    note(GetActiveProcessorGroupCount() <= GetMaximumProcessorGroupCount());
    note(GetActiveProcessorCount(current.group) == s.count);
    note(GetMaximumProcessorCount(current.group) >= s.count);
    note(GetActiveProcessorCount(65535u) >= s.count);
    note(GetMaximumProcessorCount(65535u) >= GetActiveProcessorCount(65535u));
    note(GetActiveProcessorCount(65534u));
    note(GetLastError());
    note(GetMaximumProcessorCount(65534u));
    note(GetLastError());
    Q mask = 0, system = 0;
    note(GetProcessAffinityMask(self, &mask, &system));
    note(mask && !(mask & ~system));
    note(system == s.mask);
    note(GetProcessAffinityMask(0, &mask, &system));
    note(GetLastError());
}
static void machine(H self) {
    W process = 7, native = 7;
    int wow = 4;
    SetLastError(44);
    note(IsWow64Process(self, &wow));
    note(wow);
    note(IsWow64Process2(self, &process, &native));
    note(process);
    note(native);
    note(GetLastError());
    note(IsWow64Process2(self, &process, 0));
    note(process);
    Machine m = {44, 55, 66};
    note(GetProcessInformation(self, 9, &m, sizeof m));
    note(m.machine);
    note(m.reserved);
    note(m.attributes);
    U flags = 9;
    note(GetMachineTypeAttributes(native, &flags));
    note(flags);
    note(GetProcessInformation(self, 9, &m, sizeof m - 1));
    note(GetLastError());
    note(IsWow64Process(0, &wow));
    note(GetLastError());
    note(IsWow64Process2(0, &process, &native));
    note(GetLastError());
}
static void identity(H self) {
    H thread = GetCurrentThread();
    note(self == (H)-1 && thread == (H)-2);
    note(GetProcessIdOfThread(thread) == GetCurrentProcessId());
    note(GetThreadId(thread) == GetCurrentThreadId());
    U code = 0;
    note(GetExitCodeThread(thread, &code));
    note(code);
    Q low = 0, high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    note(low < (Q)&code && (Q)&code < high);
    note(!(low & 4095) && !(high & 4095));
    U got = 71;
    Basic b;
    SetLastError(57);
    note(NtQueryInformationProcess(self, 0, &b, sizeof b - 1, &got));
    note(got);
    note(NtQueryInformationProcess(self, 0, &b, sizeof b, &got));
    note(got);
    note(GetLastError());
    note(b.status);
    note(b.pid == GetCurrentProcessId());
    note(b.peb && b.peb[2] == (Q)GetModuleHandleW(0));
    note(b.affinity != 0);
    note(b.priority > 0);
    Q wow = 99;
    note(NtQueryInformationProcess(self, 26, &wow, sizeof wow, &got));
    note(got);
    note(wow);
    note(NtQueryInformationProcess(0, 0, &b, sizeof b, &got));
    note(GetLastError());
}
void start(void) {
    H self = GetCurrentProcess();
    processor(self);
    machine(self);
    identity(self);
    output[95] = used;
    U done;
    if (!WriteFile(GetStdHandle(-11), output, sizeof output, &done, 0) || done != sizeof output)
        ExitProcess(98);
    ExitProcess(0);
}
