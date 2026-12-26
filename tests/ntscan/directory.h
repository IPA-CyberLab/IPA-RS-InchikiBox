#include "../handleinfo/api.h"
typedef struct {
    W len, max;
    const W *text;
} String;
typedef struct {
    U size;
    H root;
    String *name;
    U flags;
    H security, qos;
} Attr;
API int CreateDirectoryW(const W *, H);
API int RemoveDirectoryW(const W *);
API H GetCurrentProcess(void);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API U NtCreateFile(H *, U, Attr *, IO *, Q *, U, U, U, U, H, U);
API U NtQueryDirectoryFile(H, H, H, H, IO *, void *, U, U, B, String *, B);
API U NtQueryDirectoryFileEx(H, H, H, H, IO *, void *, U, U, U, String *);
static const W folder[] = L"列挙";
static H directory;
static Q first_id;
static H open_dir(U rights) {
    H h = CreateFileW(folder, rights, 7, 0, 3, 0x02000000, 0);
    CHECK(h && h != INVALID, 81);
    return h;
}
static void make_file(const W *name) {
    H h = CreateFileW(name, ACCESS, 7, 0, 1, 128, 0);
    CHECK(h != INVALID, 82);
    U n = 0;
    CHECK(WriteFile(h, "test", 4, &n, 0) && n == 4, 83);
    CHECK(NtQueryInformationFile(h, &io, &data, 8, 6) == 0, 84);
    first_id = data.q[0];
    CHECK(CloseHandle(h), 85);
}
static void setup(void) {
    begin();
    CHECK(CreateDirectoryW(folder, 0), 86);
    CHECK(CreateDirectoryW(L"列挙\\子", 0), 87);
    make_file(L"列挙\\亜.TXT");
    make_file(L"列挙\\b.bin");
    make_file(L"列挙\\alpha.txt");
    directory = open_dir(0x80000000u);
}
static __declspec(noreturn) void end_scan(void) {
    CHECK(CloseHandle(directory) && DeleteFileW(L"列挙\\亜.TXT") && DeleteFileW(L"列挙\\b.bin") &&
              DeleteFileW(L"列挙\\alpha.txt") && RemoveDirectoryW(L"列挙\\子") &&
              RemoveDirectoryW(folder),
          88);
    finish();
}
static U names(H h, U size, U flags, String *pattern, int ex) {
    prepare();
    U status = ex ? NtQueryDirectoryFileEx(h, 0, 0, 0, &io, &data, size, 12, flags, pattern)
                  : NtQueryDirectoryFile(h, 0, 0, 0, &io, &data, size, 12, (flags & 2) != 0,
                                         pattern, flags & 1);
    note(status);
    note(io.status);
    note((U)io.information);
    note(data.x[0]);
    note(data.x[2]);
    note(data.w[6]);
    note(data.w[7]);
    return status;
}
