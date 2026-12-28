// Verify the stride of the Win64 legacy standard streams through _fileno.
// Numbered locks and invalid operations are only exercised in InchikiBox.
#include "../msipkg/output.h"
API B *__iob_func(void);
API int _fileno(void *);
API Q _get_osfhandle(int);
API Q GetModuleHandleW(const W *);
API void *GetProcAddress(Q, const char *);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API Q CreateEventW(void *, int, int, const W *);
API int SetEvent(Q);
API D WaitForSingleObject(Q, D);
static void (*lock)(int), (*unlock)(int), (*enter)(void *), (*leave)(void *);
static void *stream;
static Q ready;
static volatile D trace;
static D worker(void *arg) {
    if ((Q)arg == 2) {
        unlock(7);
        ExitProcess(99);
    }
    lock(6);
    unlock(6);
    CHECK(SetEvent(ready), 31);
    if (arg)
        enter(stream);
    else
        lock(7);
    trace = trace * 10 + 2;
    if (arg)
        leave(stream);
    else
        unlock(7);
    return 0;
}
static void check_lock(int mode) {
    if (mode == 1) {
        enter(stream);
        enter(stream);
    } else
        lock(7);
    ready = CreateEventW(0, 0, 0, 0);
    trace = 1;
    Q t = CreateThread(0, 0, worker, (void *)(Q)mode, 0, 0);
    CHECK(t && ready && !WaitForSingleObject(ready, 5000), 17);
    CHECK(WaitForSingleObject(t, 2) == 258 && trace == 1, 18);
    if (mode) {
        leave(stream);
        CHECK(WaitForSingleObject(t, 2) == 258 && trace == 1, 19);
        leave(stream);
    } else
        unlock(7);
    CHECK(!WaitForSingleObject(t, 5000) && trace == 12, 20);
    CHECK(CloseHandle(ready) && CloseHandle(t), 21);
}
void start(void) {
    B *base = __iob_func();
    CHECK(base && base == __iob_func(), 10);
    stream = base + 48;
    CHECK(_fileno(stream) == 1 && _fileno(base + 96) == 2, 11);
    CHECK(_get_osfhandle(1) == GetStdHandle(-11), 12);
    const W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        ++n;
    if (private_profile() || (n >= 12 && same(cmd + n - 12, L" wrong-owner"))) {
        Q dll = GetModuleHandleW(L"MSVCRT.DLL");
        lock = GetProcAddress(dll, "_lock");
        unlock = GetProcAddress(dll, "_unlock");
        enter = GetProcAddress(dll, "_lock_file");
        leave = GetProcAddress(dll, "_unlock_file");
        CHECK(lock && unlock && enter && leave, 15);
        if (!private_profile())
            check_lock(2);
        CHECK(_fileno(base) == 0, 16);
        check_lock(0);
        check_lock(1);
        *(D *)(base + 48 + 28) = 0xffff;
        CHECK(_fileno(stream) == 1 && _get_osfhandle(1) == GetStdHandle(-11), 22);
    }
    append("stdout=1 stderr=2 handle=1");
    finish(0);
}
