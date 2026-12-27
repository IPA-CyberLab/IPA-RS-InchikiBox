// This fixture is confined to the virtual station. No host filesystem or
// reference-machine registry locations are used by the test runner.
#include "../imgpath/api.h"
API U RegCreateKeyExW(H, const W *, U, W *, U, U, H, H *, U *);
API U RegCloseKey(H);
API H FindFirstFileW(const W *, H);
API int FindClose(H);
API int DeleteFileW(const W *);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API U ResumeThread(H);
static U worker(H p) {
    return p != 0;
}
static _Alignas(8) unsigned char entry[592];
static W path[512];
static char bytes[512];
void start(void) {
    U n = COUNT(path), a = COUNT(bytes);
    H me = GetCurrentProcess();
    CHECK(QueryFullProcessImageNameW(me, 0, path, &n), 1);
    note(equal(path, L"C:\\Inchiki\\日本.exe"));
    CHECK(QueryFullProcessImageNameA(me, 0, bytes, &a), 2);
    const char name[] = "C:\\Inchiki\\\x93\xfa\x96\x7b.exe";
    note(a + 1 == sizeof name && same_text(bytes, name, sizeof name));
    a = COUNT(path);
    CHECK(QueryFullProcessImageNameW(me, 1, path, &a), 3);
    note(equal(path, L"\\Device\\InchikiVolume1\\Inchiki\\日本.exe"));
    U base = handles();
    H file = CreateFileW(L"count.dat", 0x40000000, 7, 0, 1, 0, 0);
    CHECK(file != (H)-1, 4);
    note(handles() == base + 1);
    H find = FindFirstFileW(L"*.dat", entry);
    CHECK(find != (H)-1, 5);
    note(handles() == base + 2);
    U created;
    H key;
    CHECK(!RegCreateKeyExW((H)0xffffffff80000001ull, L"Software\\InchikiHandleTest", 0, 0, 0,
                           0x20019, 0, &key, &created),
          6);
    note(handles() == base + 3);
    H thread = CreateThread(0, 0, worker, 0, 4, 0);
    CHECK(thread, 7);
    note(handles() == base + 4);
    CHECK(ResumeThread(thread) == 1 && !WaitForSingleObject(thread, 4000), 8);
    note(handles() == base + 4);
    CHECK(CloseHandle(thread), 9);
    note(handles() == base + 3);
    CHECK(!RegCloseKey(key), 10);
    note(handles() == base + 2);
    CHECK(CloseHandle(file), 11);
    note(handles() == base + 1);
    CHECK(FindClose(find) && DeleteFileW(L"count.dat"), 12);
    note(handles() == base);
    done();
}
