// Only flat names in a disposable working directory. The same PE runs on
// a fresh directory and after a prior commit by the opposite machine.
typedef unsigned int U;
typedef unsigned short W;
typedef void *H;
typedef long long Size;
#define API __declspec(dllimport)
API H CreateFileW(const W *, U, U, H, U, U, H);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int SetFilePointerEx(H, Size, Size *, U);
API int GetFileSizeEx(H, Size *);
API U GetFileType(H);
API int SetEndOfFile(H);
API U GetFileAttributesW(const W *);
API int DeleteFileW(const W *);
API int MoveFileW(const W *, const W *);
API int MoveFileExW(const W *, const W *, U);
API int CopyFileW(const W *, const W *, int);
API U GetLastError(void);
API H GetStdHandle(U);
API int CloseHandle(H);
API __declspec(noreturn) void ExitProcess(U);
#define BAD ((H) - 1)
#define READ 0x80000000u
#define BOTH 0xc0000000u
#define OPEN(p, r, s, d) CreateFileW(p, r, s, 0, d, 128, 0)
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static const W final[] = L"保存.bin", edit[] = L"原稿.tmp", backup[] = L"控え.bin",
               moved[] = L"移動.bin";
static const unsigned char data[] = {'A', 'B', 0, 0, 'Q', 'Z'};
static void verify(const W *name) {
    unsigned char got[8];
    U n;
    H h = OPEN(name, READ, 1, 3);
    CHECK(h != BAD && ReadFile(h, got, sizeof got, &n, 0) && n == sizeof data, 31);
    for (U i = 0; i < n; i++)
        CHECK(got[i] == data[i], 32);
    CHECK(CloseHandle(h), 33);
}
void start(void) {
    U n, visit = 1;
    Size size, pos;
    if (GetFileAttributesW(final) != ~0u) {
        verify(final);
        visit = 2;
    } else
        CHECK(GetLastError() == 2, 1);
    CHECK(!DeleteFileW(edit) && GetLastError() == 2, 2);
    H f = OPEN(edit, BOTH, 0, 1);
    CHECK(f != BAD && GetFileType(f) == 1, 3);
    CHECK(!DeleteFileW(edit) && GetLastError() == 32, 4);
    CHECK(WriteFile(f, "ABCD", 4, &n, 0) && n == 4, 5);
    CHECK(SetFilePointerEx(f, -2, &pos, 2) && pos == 2 && SetEndOfFile(f), 6);
    CHECK(GetFileSizeEx(f, &size) && size == 2, 7);
    CHECK(!SetFilePointerEx(f, -3, &pos, 1) && GetLastError() == 131, 8);
    CHECK(SetFilePointerEx(f, 0, &pos, 1) && pos == 2, 9);
    CHECK(SetFilePointerEx(f, 5, 0, 0) && WriteFile(f, "Z", 1, &n, 0) && n == 1, 10);
    CHECK(SetFilePointerEx(f, -2, &pos, 2) && pos == 4 && WriteFile(f, "Q", 1, &n, 0), 11);
    CHECK(GetFileSizeEx(f, &size) && size == 6 && CloseHandle(f), 12);
    CHECK(OPEN(edit, BOTH, 0, 1) == BAD && GetLastError() == 80, 13);
    f = OPEN(edit, READ, 1, 4);
    CHECK(f != BAD && GetLastError() == 183 && GetFileSizeEx(f, &size) && size == 6 &&
              CloseHandle(f),
          14);
    CHECK(CopyFileW(edit, backup, 1), 15);
    CHECK(!CopyFileW(edit, backup, 1) && GetLastError() == 80, 16);
    CHECK(MoveFileW(backup, moved), 17);
    CHECK(!MoveFileW(edit, moved) && GetLastError() == 183, 18);
    CHECK(GetFileAttributesW(backup) == ~0u && GetLastError() == 2, 19);
    verify(moved);
    f = OPEN(moved, BOTH, 7, 5);
    CHECK(f != BAD && GetFileSizeEx(f, &size) && size == 0 && CloseHandle(f), 20);
    CHECK(CopyFileW(edit, moved, 0), 21);
    f = OPEN(moved, READ, 7, 3);
    CHECK(f != BAD && DeleteFileW(moved) && GetFileSizeEx(f, &size) && size == 6, 22);
    CHECK(CloseHandle(f) && GetFileAttributesW(moved) == ~0u && GetLastError() == 2, 23);
    CHECK(MoveFileExW(edit, final, 1), 24);
    verify(final);
    CHECK(WriteFile(GetStdHandle(-11), &visit, 1, &n, 0) && n == 1, 25);
    ExitProcess(0);
}
