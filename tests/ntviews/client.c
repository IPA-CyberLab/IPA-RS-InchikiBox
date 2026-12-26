// This probe operates on its own address space and a fresh scratch file.
// It never requests executable mappings, inheritance or cross-process access.
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
typedef unsigned short W;
typedef volatile unsigned char *P;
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
API int ReadFile(H, H, U, U *, H);
API int CloseHandle(H);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int DeleteFileW(const W *);
API __declspec(noreturn) void ExitProcess(U);
API Q VirtualQuery(P, Info *, Q);
API H CreateFileMappingA(H, H, U, U, U, const char *);
API H OpenFileMappingA(U, int, const char *);
API P MapViewOfFile(H, U, U, U, Q);
API P MapViewOfFileEx(H, U, U, U, Q, P);
API int UnmapViewOfFile(P);
API int FlushViewOfFile(P, Q);
API U NtCreateSection(H *, U, H, Q *, U, U, H);
API U NtMapViewOfSection(H, H, P *, Q, Q, Q *, Q *, U, U, U);
API U NtUnmapViewOfSection(H, P);
API U NtClose(H);
API U RtlNtStatusToDosError(U);
enum { SectionCommit = 0x08000000 };
static U output[96], used;
static void note(U x) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = x;
}
static void region(P p) {
    Info i;
    if (VirtualQuery(p, &i, sizeof i) != sizeof i)
        ExitProcess(10);
    note(i.root == p);
    note(i.initial);
    note(i.size);
    note(i.state);
    note(i.protect);
    note(i.kind);
}
static H self;
static P map(H section, Q length, U protect) {
    P p = 0;
    Q at = 0;
    U result = NtMapViewOfSection(section, self, &p, 0, 0, &at, &length, 2, 0, protect);
    note(result);
    note(length);
    if (result || !p || at || ((Q)p & 65535))
        ExitProcess(11);
    return p;
}
static void anonymous(void) {
    H s;
    Q size = 8193;
    SetLastError(0x1012);
    if (NtCreateSection(&s, 6, 0, &size, 4, SectionCommit, 0))
        ExitProcess(1);
    note(size);
    note(GetLastError());
    P a = map(s, 0, 4), b = map(s, 1, 2);
    region(a);
    region(b);
    P c = MapViewOfFileEx(s, 4, 0, 0, 0, 0);
    if (!c)
        ExitProcess(2);
    region(c);
    note(a != b && a != c && b != c);
    note(NtClose(s));
    note(a[0]);
    note(c[8192]);
    a[0] = 13;
    a[4095] = 91;
    a[8192] = 240;
    note(b[0]);
    note(b[4095]);
    note(c[8192]);
    note(NtUnmapViewOfSection(self, a + 8192));
    note(c[4095]);
    note(UnmapViewOfFile(b));
    note(NtUnmapViewOfSection(self, c));
    note(NtUnmapViewOfSection(self, c));
    note(NtUnmapViewOfSection(0, c));
}
static void rights(void) {
    H s;
    Q n = 4096;
    if (NtCreateSection(&s, 4, 0, &n, 4, SectionCommit, 0))
        ExitProcess(3);
    P v = 0;
    n = 0;
    note(NtMapViewOfSection(s, self, &v, 0, 0, 0, &n, 2, 0, 4));
    note(!v);
    note(n);
    P r = map(s, 0, 2);
    note(r[0]);
    note(UnmapViewOfFile(r));
    note(CloseHandle(s));
    n = 4096;
    if (NtCreateSection(&s, 6, 0, &n, 2, SectionCommit, 0))
        ExitProcess(4);
    n = 0;
    v = 0;
    note(NtMapViewOfSection(s, self, &v, 0, 0, 0, &n, 2, 0, 4));
    note(!v);
    n = 5000;
    v = 0;
    note(NtMapViewOfSection(s, self, &v, 0, 0, 0, &n, 2, 0, 2));
    note(n);
    note(NtMapViewOfSection(0, self, &v, 0, 0, 0, &n, 2, 0, 2));
    note(NtMapViewOfSection(s, 0, &v, 0, 0, 0, &n, 2, 0, 2));
    note(NtClose(s));
}
static void named(void) {
    const char *name = "Local\\InchikiBox-Shared-75C79D24";
    H w = CreateFileMappingA((H)-1, 0, 4, 0, 5000, name);
    if (!w || GetLastError() == 183)
        ExitProcess(5);
    H read = OpenFileMappingA(4, 0, name);
    if (!read)
        ExitProcess(6);
    P a = map(w, 0, 4), b = map(read, 0, 2);
    note(!MapViewOfFile(read, 2, 0, 0, 0));
    note(GetLastError());
    note(CloseHandle(w));
    note(NtClose(read));
    a[4999] = 73;
    note(b[4999]);
    note(UnmapViewOfFile(a));
    note(UnmapViewOfFile(b));
}
static void file(void) {
    const W *name = L"共有試験.bin";
    H f = CreateFileW(name, 0xc0000000, 0, 0, 1, 128, 0), s;
    if (f == (H)-1)
        ExitProcess(7);
    Q size = 8192;
    if (NtCreateSection(&s, 6, 0, &size, 4, SectionCommit, f))
        ExitProcess(8);
    P a = map(s, 0, 4), b = MapViewOfFile(s, 4, 0, 0, 0);
    if (!b)
        ExitProcess(9);
    region(a);
    note(NtClose(s));
    a[2] = 14;
    a[4099] = 71;
    note(b[4099]);
    note(FlushViewOfFile(a, 0));
    note(NtUnmapViewOfSection(self, a + 1));
    note(UnmapViewOfFile(b));
    static unsigned char data[8192];
    U n = 0;
    note(ReadFile(f, data, sizeof data, &n, 0));
    note(n);
    note(data[2]);
    note(data[4099]);
    note(CloseHandle(f));
    note(DeleteFileW(name));
}
void start(void) {
    self = GetCurrentProcess();
    anonymous();
    rights();
    named();
    file();
    note(RtlNtStatusToDosError(0xc0000019));
    note(RtlNtStatusToDosError(0xc000001f));
    note(RtlNtStatusToDosError(0xc000004e));
    output[95] = used;
    U done;
    if (!WriteFile(GetStdHandle(-11), output, sizeof output, &done, 0) || done != sizeof output)
        ExitProcess(98);
    ExitProcess(0);
}
