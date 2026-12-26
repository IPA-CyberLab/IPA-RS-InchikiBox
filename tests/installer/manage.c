// Self-contained test installer. Only create new objects. For removal
// require both the installation marker and the exact embedded payload.
#include "common.h"
#include "payload.h"
typedef struct {
    U size;
    unsigned char rest[100];
} Startup;
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
API H CreateFileW(const W *, U, U, H, U, U, H);
API int ReadFile(H, H, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int FlushFileBuffers(H);
API int DeleteFileW(const W *);
API int CloseHandle(H);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API U WaitForSingleObject(H, U);
API int GetExitCodeProcess(H, U *);
#ifdef REMOVE
void start(void) {
    H key;
    CHECK(!RegOpenKeyExW(ROOT, KEY, 0, 1, &key), 1);
    CHECK(check_title(key) && !RegCloseKey(key), 2);
    H f = CreateFileW(APP, 0x80000000, 0, 0, 3, 128, 0);
    CHECK(f != (H)-1, 3);
    unsigned char bytes[128];
    U n;
    for (U i = 0; i < sizeof payload; i += sizeof bytes) {
        CHECK(ReadFile(f, bytes, sizeof bytes, &n, 0) && n == sizeof bytes, 4);
        for (U j = 0; j < sizeof bytes; j++)
            CHECK(bytes[j] == payload[i + j], 5);
    }
    CHECK(ReadFile(f, bytes, 1, &n, 0) && !n && CloseHandle(f), 6);
    CHECK(DeleteFileW(APP), 7);
    CHECK(!RegDeleteKeyW(ROOT, KEY), 8);
    ExitProcess(0);
}
#else
static U configure(H key, H f) {
    U n, zero = 0;
    if (!WriteFile(f, payload, sizeof payload, &n, 0) || n != sizeof payload ||
        !FlushFileBuffers(f))
        return 3;
    if (RegSetValueExW(key, L"題名", 0, 1, caption, sizeof caption) ||
        RegSetValueExW(key, L"起動回数", 0, 4, &zero, 4) || RegFlushKey(key))
        return 4;
    return 0;
}
static U first_launch(void) {
    Startup s = {sizeof s};
    Child c;
    if (!CreateProcessW(APP, 0, 0, 0, 0, 0, 0, 0, &s, &c))
        return 5;
    if (WaitForSingleObject(c.process, 4000) != 0)
        return 6;
    U code;
    if (!GetExitCodeProcess(c.process, &code) || code != 41)
        return 7;
    if (!CloseHandle(c.thread) || !CloseHandle(c.process))
        return 8;
    return 0;
}
void start(void) {
    H key;
    U disposition;
    CHECK(!RegCreateKeyExW(ROOT, KEY, 0, 0, 0, 3, 0, &key, &disposition), 1);
    if (disposition != 1) {
        RegCloseKey(key);
        ExitProcess(183);
    }
    H f = CreateFileW(APP, 0x40000000, 0, 0, 1, 128, 0);
    U result = f == (H)-1 ? 2 : configure(key, f);
    if (f != (H)-1)
        CHECK(CloseHandle(f), 9);
    CHECK(!RegCloseKey(key), 10);
    if (!result)
        result = first_launch();
    if (result) {
        if (f != (H)-1)
            CHECK(DeleteFileW(APP), 11);
        CHECK(!RegDeleteKeyW(ROOT, KEY), 12);
    }
    ExitProcess(result);
}
#endif
