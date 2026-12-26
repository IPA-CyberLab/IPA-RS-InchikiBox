// Self-contained LLP64 file tests. All files are relative to a disposable
// working directory. CREATE_NEW protects against an existing fixture.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned char B;
typedef unsigned long long Q;
typedef void *H;
typedef struct {
    U status;
    Q information;
} IO;
typedef union {
    Q q[128];
    U x[256];
    W w[512];
    B b[1024];
} Data;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API void SetLastError(U);
API U GetLastError(void);
API __declspec(noreturn) void ExitProcess(U);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int WriteFile(H, const void *, U, U *, H);
API int ReadFile(H, void *, U, U *, H);
API int CloseHandle(H);
API int GetFileInformationByHandle(H, void *);
API int GetFileInformationByHandleEx(H, U, void *, U);
API int SetFileInformationByHandle(H, U, const void *, U);
API int GetFileSizeEx(H, Q *);
API int GetFileTime(H, Q *, Q *, Q *);
API int SetFileTime(H, const Q *, const Q *, const Q *);
API int SetFilePointerEx(H, Q, Q *, U);
API U GetFileAttributesW(const W *);
API int GetFileAttributesExW(const W *, U, void *);
API int SetFileAttributesW(const W *, U);
API int DeleteFileW(const W *);
API int MoveFileW(const W *, const W *);
API int CopyFileW(const W *, const W *, int);
API U NtQueryInformationFile(H, IO *, void *, U, U);
API U NtSetInformationFile(H, IO *, const void *, U, U);
API U NtClose(H);
API U GetCurrentDirectoryW(U, W *);
API U NtOpenFile(H *, U, void *, IO *, U, U);
_Static_assert(sizeof(IO) == 16 && __builtin_offsetof(IO, information) == 8, "IO_STATUS_BLOCK");
#define CHECK(test, n)                                                                             \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
#define INVALID ((H) - 1)
#define ACCESS 0xc0010000u
#define MARK 0x12345678u
static const W path[] = L"書類7.TXT";
static H file;
static IO io;
static Data data;
static U output[96], used;
static void note(U v) {
    CHECK(used < 95, 100);
    output[used++] = v;
}
static void begin(void) {
    file = CreateFileW(path, ACCESS, 7, 0, 1, 128, 0);
    CHECK(file != INVALID, 90);
}
static void prepare(void) {
    for (U i = 0; i < 40; i++)
        data.x[i] = 0x55555555;
    io.status = MARK;
    io.information = MARK;
    SetLastError(MARK);
}
static __declspec(noreturn) void finish(void) {
    CHECK(CloseHandle(file) && DeleteFileW(path), 91);
    output[95] = used;
    U bytes;
    ExitProcess(WriteFile(GetStdHandle(-11), output, sizeof output, &bytes, 0) &&
                        bytes == sizeof output
                    ? 0
                    : 92);
}
