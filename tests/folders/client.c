// Run twice in a new, dedicated test volume or an empty disposable directory.
// No host path or unrelated directory contents are included in the result.
typedef unsigned U;
typedef unsigned short W;
typedef void *H;
typedef struct {
    U low, high;
} Stamp;
typedef struct {
    U attributes;
    Stamp created, accessed, written;
    U size_high, size;
} Attributes;
typedef struct {
    Attributes stat;
    U reserved[2];
    W name[260], alternate[14];
} Entry;
_Static_assert(sizeof(Entry) == 592 && sizeof(Attributes) == 36, "Windows directory records");
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API int ReadFile(H, void *, U, U *, H);
API U GetLastError(void);
API int CloseHandle(H);
API int CreateDirectoryW(const W *, H);
API int RemoveDirectoryW(const W *);
API U GetCurrentDirectoryW(U, W *);
API int SetCurrentDirectoryW(const W *);
API U GetFullPathNameW(const W *, U, W *, W **);
API H CreateFileW(const W *, U, U, H, U, U, H);
API U GetFileAttributesW(const W *);
API int GetFileAttributesExW(const W *, U, Attributes *);
API int DeleteFileW(const W *);
API int CopyFileW(const W *, const W *, int);
API int MoveFileW(const W *, const W *);
API H FindFirstFileW(const W *, Entry *);
API int FindNextFileW(H, Entry *);
API int FindClose(H);
API int SetFileTime(H, const Stamp *, const Stamp *, const Stamp *);
API int GetFileTime(H, Stamp *, Stamp *, Stamp *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define INVALID ((H) - 1)
#define DIR L"資料"
#define SUB L"資料\\保存"
#define FILE L"記録 A.TxT"
#define PATH SUB L"\\" FILE
static const Stamp fixed = {0x19ab8400, 0x1d78000};
static U record[16];
static W base[260], full[260];
static Entry item;
static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int stamp(Stamp *s) {
    return s->low == fixed.low && s->high == fixed.high;
}
static void finish(void) {
    U n;
    CHECK(WriteFile(GetStdHandle(-11), record, 64, &n, 0) && n == 64, 80);
    ExitProcess(0);
}
static void files(void) {
    H h = FindFirstFileW(L"*.txt", &item);
    CHECK(h != INVALID, 30);
    U seen = 0;
    do {
        U which = same(item.name, FILE) ? 1 : same(item.name, L"12.txt") ? 2 : 0;
        CHECK(which && !(seen & which), 31);
        CHECK(!item.stat.size_high && item.stat.size == 4 && !(item.stat.attributes & 16), 32);
        if (which == 1)
            CHECK(stamp(&item.stat.written), 33);
        seen |= which;
    } while (FindNextFileW(h, &item));
    record[10] = seen;
    record[11] = GetLastError();
    CHECK(FindClose(h), 34);
    CHECK(FindFirstFileW(L"*.missing", &item) == INVALID, 35);
    record[12] = GetLastError();
    h = FindFirstFileW(L"?2.t?t", &item);
    CHECK(h != INVALID && same(item.name, L"12.txt") && FindClose(h), 36);
    h = FindFirstFileW(L"記録 a.txt", &item);
    CHECK(h != INVALID && same(item.name, FILE) && FindClose(h), 37);
}
void start(void) {
    U len = GetCurrentDirectoryW(260, base);
    CHECK(len && len < 200 && GetCurrentDirectoryW(0, 0) == len + 1, 1);
    W *part = 0;
    U need = GetFullPathNameW(L".\\資料\\仮\\..\\保存\\" FILE, 0, 0, 0);
    U path = GetFullPathNameW(L".\\資料\\仮\\..\\保存\\" FILE, 260, full, &part);
#ifdef MEASURE_PATH
    const W *original = L".\\資料\\仮\\..\\保存\\" FILE;
    record[0] = need - len;
    record[1] = path - len;
    record[2] = part ? part - full - len : 0;
    record[3] = part && same(part, FILE);
    record[4] = path > len && path < 260 && same(full + len, L"\\" PATH);
    record[5] = GetFullPathNameW(original, 1, full, 0) - len;
    record[6] = GetFullPathNameW(original, path, full, 0) - len;
    record[7] = GetFullPathNameW(original, path + 1, full, 0) - len;
    record[8] = GetFullPathNameW(original, need, full, 0) - len;
    record[9] = GetFullPathNameW(PATH, 0, 0, 0) - len;
    record[10] = GetFullPathNameW(L".", 0, 0, 0) - len;
    record[11] = GetFullPathNameW(L".", 260, full, 0) - len;
    record[12] = GetFullPathNameW(L".\\", 0, 0, 0) - len;
    record[13] = GetFullPathNameW(L".\\", 260, full, 0) - len;
    record[14] = GetFullPathNameW(L".\\Name.exe", 0, 0, 0) - len;
    record[15] = GetFullPathNameW(L".\\Name.exe", 260, full, 0) - len;
    finish();
#elif defined(RECORD_DIRECTORY)
    CHECK(path < 260 && path > len, 25);
    CHECK(part && same(part, FILE), 26);
    CHECK(same(full + len, L"\\" PATH), 27);
#else
    CHECK(need == path + 1 && path < 260 && path > len && part && same(part, FILE) &&
              same(full + len, L"\\" PATH),
          2);
#endif
    record[1] = need - len;
    record[2] = part - full - len;
    if (GetFileAttributesW(DIR) == ~0u) {
        record[0] = 1;
        CHECK(!CreateDirectoryW(SUB, 0), 3);
        record[3] = GetLastError();
        CHECK(CreateDirectoryW(DIR, 0) && CreateDirectoryW(SUB, 0), 4);
        CHECK(!CreateDirectoryW(DIR, 0), 5);
        record[4] = GetLastError();
        CHECK(SetCurrentDirectoryW(SUB), 6);
        H f = CreateFileW(FILE, 0xc0000000, 1, 0, 1, 128, 0);
        U count;
        CHECK(f != INVALID && WriteFile(f, "desk", 4, &count, 0) && count == 4, 7);
        CHECK(SetFileTime(f, 0, 0, &fixed) && CloseHandle(f), 8);
        CHECK(CopyFileW(FILE, L"..\\控え.tmp", 1) && MoveFileW(L"..\\控え.tmp", L"12.txt"), 9);
        CHECK(!SetCurrentDirectoryW(L"不在"), 10);
        record[5] = GetLastError();
    } else {
        record[0] = 2;
        CHECK(SetCurrentDirectoryW(SUB), 11);
        H h = CreateFileW(L"記録 a.txt", 0x80000000, 1, 0, 3, 128, 0);
        U n = 0, data = 0;
        CHECK(h != INVALID && ReadFile(h, &data, 4, &n, 0) && n == 4 && data == 0x6b736564, 12);
        Stamp got, created;
        CHECK(GetFileTime(h, &created, 0, &got) && stamp(&got) && (created.low || created.high) &&
                  CloseHandle(h),
              13);
    }
    Attributes stat;
    CHECK(GetFileAttributesExW(full, 0, &stat) && stamp(&stat.written), 14);
    record[6] = stat.attributes & 0x30;
    record[7] = stat.size;
    record[8] = GetCurrentDirectoryW(0, 0) - len;
    record[9] = GetFileAttributesW(L".") & 16;
    files();
    CHECK(SetCurrentDirectoryW(L"..") && SetCurrentDirectoryW(L".."), 15);
    CHECK(GetCurrentDirectoryW(260, full) == len && same(full, base), 16);
    CHECK(!RemoveDirectoryW(SUB), 17);
    record[13] = GetLastError();
    H dir = FindFirstFileW(L"資料\\保*", &item);
    CHECK(dir != INVALID && same(item.name, L"保存") && FindClose(dir), 18);
    record[14] = item.stat.attributes & 16;
    if (record[0] == 2) {
        CHECK(DeleteFileW(PATH) && DeleteFileW(SUB L"\\12.txt"), 19);
        CHECK(RemoveDirectoryW(SUB) && RemoveDirectoryW(DIR), 20);
        CHECK(GetFileAttributesW(PATH) == ~0u, 21);
        record[15] = GetLastError();
    }
    finish();
}
