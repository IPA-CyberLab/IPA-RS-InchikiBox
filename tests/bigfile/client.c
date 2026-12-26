// Both machines run the very same file twice. The second visit checks
// every byte of the original and the copy, then removes both files.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned char B;
typedef unsigned long long Q;
typedef void *H;
typedef struct {
    U status;
    Q count;
} Result;
typedef struct {
    H base, allocation;
    U initial;
    Q bytes;
    U state, protect, kind;
} Info;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int SetFilePointerEx(H, Q, Q *, U);
API int SetEndOfFile(H);
API int GetFileSizeEx(H, Q *);
API int CloseHandle(H);
API int CopyFileW(const W *, const W *, int);
API int DeleteFileW(const W *);
API int FlushFileBuffers(H);
API H CreateFileMappingW(H, H, U, U, U, const W *);
API H MapViewOfFile(H, U, U, U, Q);
API int FlushViewOfFile(const void *, Q);
API int UnmapViewOfFile(const void *);
API Q VirtualQuery(const void *, Info *, Q);
API U NtWriteFile(H, H, H, H, Result *, const void *, U, Q *, U *);
API U NtReadFile(H, H, H, H, Result *, void *, U, Q *, U *);
API __declspec(noreturn) void ExitProcess(U);
#define CHECK(q, n)                                                                                \
    do {                                                                                           \
        if (!(q))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define OPEN(s, d) CreateFileW(s, 0xc0000000u, 7, 0, d, 128, 0)
#define BAD ((H) - 1)
enum { Initial = 12293, Offset = 4094, Span = 4193, Final = 16513 };
static const W first[] = L"作業.tmp", name[] = L"大きな文書.bin", copy[] = L"控え.bin";
static B data[Final + 11], compare[Final + 11];
static B value(U i) {
    return (B)(17 * i + (i >> 5) + 61);
}
static void write_document(H f, H tmp) {
    U n;
    for (U i = 0; i < Initial; i++)
        data[i] = value(i);
    CHECK(WriteFile(f, data, Initial, &n, 0) && n == Initial, 10);
    Q pos = Offset;
    Result io;
    CHECK(!NtWriteFile(f, 0, 0, 0, &io, data, Span, &pos, 0) && !io.status && io.count == Span, 11);
    CHECK(SetFilePointerEx(f, 0, &pos, 1) && pos == Offset + Span, 12);
    CHECK(SetFilePointerEx(f, Final - 1, 0, 0) && WriteFile(f, "Z", 1, &n, 0) && n == 1, 13);
    H map = CreateFileMappingW(f, 0, 4, 0, 0, 0);
    CHECK(map, 14);
    B *p = MapViewOfFile(map, 2, 0, 0, 0);
    CHECK(p && CloseHandle(map), 15);
    Info info;
    CHECK(VirtualQuery(p + 8192, &info, sizeof info) == sizeof info && info.allocation == p &&
              info.kind == 0x40000 && (Q)info.base + info.bytes >= (Q)p + Final,
          16);
    // Resize an earlier allocation while a later one is live and mapped.
    CHECK(SetFilePointerEx(tmp, 2031, 0, 0) && SetEndOfFile(tmp), 17);
    CHECK(p[Offset] == value(0) && p[8193] == value(8193 - Offset) &&
              p[Initial - 1] == value(Initial - 1) && p[Final - 1] == 'Z',
          18);
    p[Initial - 1] = 0x1b;
    CHECK(FlushViewOfFile(p + Initial - 1, 1) && UnmapViewOfFile(p), 19);
    CHECK(FlushFileBuffers(f) && CopyFileW(name, copy, 1), 20);
}
static void read_document(H f) {
    U n;
    Q pos = 0;
    Result io;
    H b = OPEN(copy, 3);
    CHECK(b != BAD, 30);
    CHECK(ReadFile(f, data, sizeof data, &n, 0) && n == Final, 31);
    CHECK(!NtReadFile(b, 0, 0, 0, &io, compare, sizeof compare, &pos, 0) && !io.status &&
              io.count == Final,
          32);
    for (U i = 0; i < Final; i++)
        CHECK(data[i] == compare[i], 33);
    for (U i = 0; i < Offset; i++)
        CHECK(data[i] == value(i), 34);
    for (U i = 0; i < Span; i++)
        CHECK(data[Offset + i] == value(i), 35);
    for (U i = Offset + Span; i < Initial - 1; i++)
        CHECK(data[i] == value(i), 36);
    CHECK(data[Initial - 1] == 0x1b && data[Final - 1] == 'Z', 37);
    for (U i = Initial; i < Final - 1; i++)
        CHECK(!data[i], 38);
    CHECK(SetFilePointerEx(b, 4097, 0, 0) && SetEndOfFile(b), 39);
    CHECK(SetFilePointerEx(b, 8191, 0, 0) && WriteFile(b, "X", 1, &n, 0) && n == 1, 40);
    CHECK(SetFilePointerEx(b, 4096, 0, 0) && ReadFile(b, data, 4096, &n, 0) && n == 4096, 41);
    CHECK(data[0] == value(2) && !data[1] && !data[4094] && data[4095] == 'X', 42);
    CHECK(CloseHandle(b) && DeleteFileW(copy), 43);
}
void start(void) {
    H tmp = OPEN(first, 1);
    U n;
    CHECK(tmp != BAD && WriteFile(tmp, "AB", 2, &n, 0) && n == 2, 1);
    H f = OPEN(name, 4);
    Q size;
    CHECK(f != BAD && GetFileSizeEx(f, &size), 2);
    if (!size)
        write_document(f, tmp);
    else {
        CHECK(size == Final, 3);
        read_document(f);
    }
    CHECK(CloseHandle(tmp) && DeleteFileW(first) && CloseHandle(f), 4);
    if (size)
        CHECK(DeleteFileW(name), 5);
    CHECK(WriteFile(GetStdHandle(-11), size ? "2" : "1", 1, &n, 0) && n == 1, 6);
    ExitProcess(0);
}
