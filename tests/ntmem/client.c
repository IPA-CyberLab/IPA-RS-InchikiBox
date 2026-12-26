// Use only pages allocated inside this process. Addresses in the report
// are offsets from that allocation so it is stable across ASLR and ISAs.
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
typedef unsigned char *P;
typedef struct {
    P base, root;
    U initial;
    Q size;
    U state, protect, kind;
} Info;
_Static_assert(sizeof(Info) == 48, "64-bit MEMORY_BASIC_INFORMATION");
#define API __declspec(dllimport)
API H GetCurrentProcess(void);
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
API P VirtualAllocEx(H, P, Q, U, U);
API int VirtualFreeEx(H, P, Q, U);
API int VirtualProtectEx(H, P, Q, U, U *);
API Q VirtualQueryEx(H, P, Info *, Q);
API U NtAllocateVirtualMemory(H, P *, Q, Q *, U, U);
API U NtFreeVirtualMemory(H, P *, Q *, U);
API U NtQueryVirtualMemory(H, P, U, Info *, Q, Q *);
API U RtlNtStatusToDosError(U);
enum { Commit = 4096, Reserve = 8192, Decommit = 16384, Release = 32768 };
static U output[96], used;
static void note(U x) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = x;
}
static void record(Info *i, P root) {
    note((Q)i->base - (Q)root);
    note(i->root == root);
    note(i->initial);
    note(i->size);
    note(i->state);
    note(i->protect);
    note(i->kind);
}
void start(void) {
    H self = GetCurrentProcess();
    P base = 0, p = 0;
    Q n = 0, r = 777;
    Info i;
    U old = 91;
    SetLastError(0x12345678);
    note(NtAllocateVirtualMemory(self, &base, 0, &n, Reserve, 4));
    note(n);
    n = 12289;
    if (NtAllocateVirtualMemory(self, &base, 0, &n, Reserve, 4))
        ExitProcess(1);
    note(GetLastError());
    note((Q)base & 65535);
    note(n);
    note(NtQueryVirtualMemory(self, base + 1, 0, &i, 47, &r));
    note(r);
    note(NtQueryVirtualMemory(self, base + 1, 0, &i, sizeof i, &r));
    note(r);
    record(&i, base);
    p = base + 8191;
    n = 2;
    note(NtAllocateVirtualMemory(self, &p, 0, &n, Commit, 4));
    note(p - base);
    note(n);
    if (p != base + 4096 || n != 8192)
        ExitProcess(2);
    note(VirtualQueryEx(self, base + 8191, &i, sizeof i));
    record(&i, base);
    p[0] = 42;
    p[8191] = 123;
    note(VirtualProtectEx(self, p + 4096, 2, 2, &old));
    note(old);
    note(NtQueryVirtualMemory(self, base + 8193, 0, &i, sizeof i, 0));
    record(&i, base);
    note(VirtualProtectEx(self, p, 8193, 2, &old));
    note(GetLastError());
    note(old);
    note(NtQueryVirtualMemory(self, p, 0, &i, sizeof i, 0));
    record(&i, base);
    note(p[0]);
    note(p[8191]);
    n = 1;
    p = base + 4101;
    SetLastError(77);
    note(NtFreeVirtualMemory(self, &p, &n, Decommit));
    note(GetLastError());
    note(p - base);
    note(n);
    note(VirtualAllocEx(self, base + 4098, 12, Commit, 4) == base + 4096);
    note(base[4096]);
    note(base[12287]);
    p = base;
    n = 4096;
    note(NtAllocateVirtualMemory(self, &p, 0, &n, Reserve, 4));
    note(n);
    p = base + 4096;
    n = 0;
    note(NtFreeVirtualMemory(self, &p, &n, Release));
    note(p - base);
    note(n);
    p = base;
    n = 0;
    note(NtFreeVirtualMemory(self, &p, &n, Decommit));
    note(n);
    note(NtQueryVirtualMemory(self, base, 0, &i, sizeof i, 0));
    record(&i, base);
    p = base;
    n = 0;
    note(NtFreeVirtualMemory(self, &p, &n, Release));
    note(n);
    p = VirtualAllocEx(self, 0, 135, Commit | Reserve, 4);
    if (!p)
        ExitProcess(3);
    note(NtQueryVirtualMemory(self, p + 1, 0, &i, sizeof i, 0));
    record(&i, p);
    note(VirtualFreeEx(self, p, 0, Release));
    n = 1;
    p = 0;
    note(NtAllocateVirtualMemory(self, &p, 0, &n, Reserve, 0));
    note(NtAllocateVirtualMemory(0, &p, 0, &n, Reserve, 4));
    note(NtQueryVirtualMemory(0, base, 0, &i, sizeof i, 0));
    note(VirtualQueryEx(0, base, &i, sizeof i));
    note(GetLastError());
    static const U errors[] = {0xc0000017, 0xc0000018, 0xc000001a, 0xc000009f,
                               0xc000002d, 0xc0000045, 0xc00000f2};
    for (U j = 0; j < sizeof errors / sizeof *errors; j++)
        note(RtlNtStatusToDosError(errors[j]));
    output[95] = used;
    U done;
    if (!WriteFile(GetStdHandle(-11), output, sizeof output, &done, 0) || done != sizeof output)
        ExitProcess(98);
    ExitProcess(0);
}
