#include "api.h"
API int GetComputerNameW(W *, D *);
API int CreateDirectoryW(const W *, void *);
API int RemoveDirectoryW(const W *);
API H CreateFileW(const W *, D, D, void *, D, D, H);
API int ReadFile(H, void *, D, D *, void *);
API int DeleteFileW(const W *);
#define FILE PATH L"\\文書"
#define UNC L"\\\\000000000000000\\sHARED箱\\"
#define FAIL ((H)~0ULL)
static W shared[] = UNC L"文書", escape[] = UNC L"..\\文書";
static void wait_state(H job, D state) {
    Status st;
    for (D i = 0; i < 300; i++) {
        CHECK(QueryServiceStatus(job, &st), 32);
        if (st.state == state)
            return;
        Sleep(2);
    }
    ExitProcess(33);
}
static void modify(H h) {
    Status st;
    CHECK(ControlService(h, 4, &st) && st.state == 4, 34);
}
static H read_open(const W *path) {
    return CreateFileW(path, 0x80000000, 7, 0, 3, 0, 0);
}
void start(void) {
    W host[32] = {0};
    D count = 32;
    CHECK(GetComputerNameW(host, &count) && count == 15, 1);
    for (D i = 0; i < count; i++)
        shared[i + 2] = escape[i + 2] = host[i];
    CHECK(CreateDirectoryW(PATH, 0), 2);
    Share *out = 0;
    CHECK(NetShareAdd(0, 2, &disk, 0) == 5 && NetShareGetInfo(0, SHARE, 1, &out) == 2310, 3);
    CHECK(read_open(shared) == FAIL && GetLastError() == 67, 4);
    H scm = OpenSCManagerW(0, 0, 1);
    CHECK(scm, 5);
    H job = OpenServiceW(scm, NAME, 0xb4);
    CHECK(job && StartServiceW(job, 0, 0), 6);
    wait_state(job, 4);
    modify(job);
    CHECK(!NetShareGetInfo(0, L"shared箱", 1, &out), 7);
    CHECK(out && equal(out->name, SHARE) && equal(out->comment, L"仕事用") && !out->kind &&
              !NetApiBufferFree(out),
          8);
    CHECK(NetShareGetInfo(0, SHARE, 2, &out) == 5 && NetShareDel(0, SHARE, 0) == 5, 9);
    CHECK(NetShareGetInfo(L"outside", SHARE, 1, &out) == 50, 10);
    CHECK(read_open(escape) == FAIL && GetLastError() == 123, 11);
    H h = CreateFileW(shared, 0x40000000, 0, 0, 1, 0, 0);
    D n = 0;
    CHECK(h != FAIL && WriteFile(h, "test", 4, &n, 0) && n == 4, 12);
    CHECK(read_open(FILE) == FAIL && GetLastError() == 32 && CloseHandle(h), 13);
    h = read_open(FILE);
    char data[4];
    CHECK(h != FAIL && ReadFile(h, data, 4, &n, 0) && n == 4 && data[0] == 't' && data[1] == 'e' &&
              data[2] == 's' && data[3] == 't' && CloseHandle(h),
          14);
    modify(job);
    CHECK(!NetShareGetInfo(0, SHARE, 1, &out) && equal(out->comment, L"変更済") &&
              !NetApiBufferFree(out),
          15);
    CHECK(DeleteFileW(FILE) && RemoveDirectoryW(PATH) && CreateDirectoryW(PATH, 0), 16);
    CHECK(read_open(shared) == FAIL && GetLastError() == 3, 17);
    modify(job);
    CHECK(read_open(shared) == FAIL && GetLastError() == 67, 18);
    CHECK(NetShareGetInfo(0, SHARE, 0, &out) == 2310 && RemoveDirectoryW(PATH), 19);
    Status st;
    CHECK(ControlService(job, 1, &st) && st.state == 3, 20);
    wait_state(job, 1);
    CHECK(CloseServiceHandle(job) && CloseServiceHandle(scm), 21);
    ExitProcess(0);
}
