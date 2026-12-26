// Run only in an empty, disposable test directory. The NT object name is
// counted, not terminated. Extra bytes beyond Length must not enter the path.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef void *H;
typedef struct {
    U status;
    Q info;
} Result;
typedef struct {
    W bytes, max;
    W *text;
} String;
typedef struct {
    U size;
    H root;
    String *name;
    U attrs;
    H security, qos;
} Attr;
typedef struct {
    Q allocation, end;
    U links;
    unsigned char pending, directory;
} Standard;
_Static_assert(sizeof(Result) == 16 && sizeof(String) == 16 && sizeof(Attr) == 48 &&
                   sizeof(Standard) == 24,
               "LLP64");
#define API __declspec(dllimport)
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API U GetCurrentDirectoryW(U, W *);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int SetFilePointerEx(H, Q, Q *, U);
API int GetFileSizeEx(H, Q *);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API __declspec(noreturn) void ExitProcess(U);
API U NtCreateFile(H *, U, Attr *, Result *, Q *, U, U, U, U, H, U);
API U NtOpenFile(H *, U, Attr *, Result *, U, U);
API U NtReadFile(H, H, H, H, Result *, void *, U, Q *, U *);
API U NtWriteFile(H, H, H, H, Result *, const void *, U, Q *, U *);
API U NtQueryInformationFile(H, Result *, void *, U, U);
API U NtSetInformationFile(H, Result *, void *, U, U);
API U NtFlushBuffersFile(H, Result *);
API U NtClose(H);
static U values[80], count;
static H file;
static Result result;
static W path[320] = L"\\??\\";
static const W tail[] = L"\\手紙.Txt";
static const W leaf[] = L"手紙.txt";
static String name;
static Attr attr;
static void note(U value) {
    if (count >= 80)
        ExitProcess(101);
    values[count++] = value;
}
static void reset(void) {
    result.status = 0x13579bdf;
    result.info = 0x2468ace0;
    SetLastError(0xaabbccdd);
}
static void record(U status) {
    note(status);
    note(result.status);
    note((U)result.info);
    note(GetLastError());
}
static void position(void) {
    Q p = 501;
    note(NtQueryInformationFile(file, &result, &p, sizeof p, 14));
    note((U)result.info);
    note((U)p);
}
#define Both 0xc0100000u
#define Sync 0x60
void start(void) {
    U at = GetCurrentDirectoryW(260, path + 4);
    if (at < 3 || at >= 260)
        ExitProcess(1);
    at += 4;
    for (U i = 0; i < sizeof tail / 2 - 1; i++)
        path[at++] = tail[i];
    path[at] = '!';
    name.bytes = (W)(at * 2);
    name.max = sizeof path;
    name.text = path;
    attr.size = sizeof attr;
    attr.attrs = 64;
    attr.name = &name;
    H other = 0;
    reset();
    record(NtOpenFile(&other, Both, &attr, &result, 7, Sync));
    reset();
    record(NtCreateFile(&file, Both, &attr, &result, 0, 128, 1, 2, Sync, 0, 0));
    if (!file)
        ExitProcess(2);
    reset();
    record(NtOpenFile(&other, Both, &attr, &result, 7, Sync));
    reset();
    record(NtWriteFile(file, 0, 0, 0, &result, "ABCDE", 5, 0, 0));
    position();
    Q p = 1;
    reset();
    record(NtWriteFile(file, 0, 0, 0, &result, "xy", 2, &p, 0));
    Q seen = 500;
    if (!SetFilePointerEx(file, 0, &seen, 1))
        ExitProcess(3);
    note((U)seen);
    p = (Q)-1;
    note(NtWriteFile(file, 0, 0, 0, &result, "!", 1, &p, 0));
    position();
    p = 2;
    note(NtSetInformationFile(file, &result, &p, sizeof p, 14));
    note((U)result.info);
    U data = 0, n;
    if (!ReadFile(file, &data, 2, &n, 0))
        ExitProcess(4);
    note(n);
    note(data);
    p = (Q)-2;
    data = 0;
    reset();
    record(NtReadFile(file, 0, 0, 0, &result, &data, 4, &p, 0));
    note(data);
    reset();
    record(NtReadFile(file, 0, 0, 0, &result, &data, 1, 0, 0));
    position();
    p = 3;
    reset();
    record(NtSetInformationFile(file, &result, &p, sizeof p, 20));
    position();
    Standard info;
    note(NtQueryInformationFile(file, &result, &info, sizeof info, 5));
    note((U)result.info);
    note((U)info.end);
    note(info.links);
    note(info.pending | info.directory);
    reset();
    record(NtQueryInformationFile(file, &result, &p, 7, 14));
    note(NtFlushBuffersFile(file, &result));
    note(NtClose(file));
    note(NtClose(file));
    file = CreateFileW(leaf, 0xc0000000u, 7, 0, 3, 128, 0);
    if (file == (H)-1)
        ExitProcess(5);
    data = 0;
    p = 0;
    reset();
    record(NtReadFile(file, 0, 0, 0, &result, &data, 4, &p, 0));
    note(data);
    note(NtClose(file));
    reset();
    record(NtCreateFile(&file, Both, &attr, &result, 0, 128, 7, 2, Sync, 0, 0));
    reset();
    record(NtCreateFile(&file, Both, &attr, &result, 0, 128, 7, 5, Sync, 0, 0));
    if (!GetFileSizeEx(file, &p))
        ExitProcess(6);
    note((U)p);
    note(CloseHandle(file));
    note(DeleteFileW(leaf));
    if (count != 80)
        ExitProcess(103);
    if (!WriteFile(GetStdHandle(-11), values, sizeof values, &n, 0) || n != sizeof values)
        ExitProcess(102);
    ExitProcess(0);
}
