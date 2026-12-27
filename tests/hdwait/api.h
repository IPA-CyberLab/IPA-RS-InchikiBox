// Duplicate only synchronization objects created by this PE. Handle
// values are opaque and recorded as relationships instead of numbers.
#include "../apcqueue/api.h"
API H GetCurrentProcess(void);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API int SetHandleInformation(H, U, U);
API int GetHandleInformation(H, U *);
API H CreateSemaphoreW(H, U, U, const unsigned short *);
API int ReleaseSemaphore(H, U, U *);
API H CreateMutexW(H, int, const unsigned short *);
API int ReleaseMutex(H);
enum { Wait = 0x100000, Modify = 2, CopyAccess = 2, CloseOriginal = 1 };
static H original, alias;
static inline void clear(void) {
    SetLastError(0x5445);
}
static inline void result(U r) {
    U e = GetLastError();
    note(r);
    note(e);
}
static inline void copy_handle(U rights, int inherit, U flags) {
    H me = GetCurrentProcess();
    alias = (H)0x12340000ull;
    clear();
    int ok = DuplicateHandle(me, original, me, &alias, rights, inherit, flags);
    result(ok);
    note(!alias ? 0 : alias == original ? 1 : alias == (H)0x12340000ull ? 2 : 3);
    if (!ok)
        alias = 0;
}
static inline int inspect(H item) {
    U flags = 0x12344321u;
    clear();
    int ok = GetHandleInformation(item, &flags);
    result(ok);
    note(flags);
    return ok;
}
static inline void poll(H item) {
    clear();
    result(WaitForSingleObject(item, 0));
}
static inline void clean(void) {
    if (alias && alias != original)
        drop(alias);
    if (inspect(original))
        drop(original);
    finish();
}
static inline void check_alias(U rights, int inherit, U options) {
    original = CreateEventW(0, 1, 0, 0);
    CHECK(original, 81);
    copy_handle(rights, inherit, options);
    int live = inspect(original);
    if (alias) {
        inspect(alias);
        poll(alias);
        clear();
        result(SetEvent(alias));
        if (live)
            poll(original);
        poll(alias);
        clear();
        result(ResetEvent(alias));
        poll(alias);
    }
    clean();
}
static inline void semaphore(U rights) {
    original = CreateSemaphoreW(0, 0, 1, 0);
    CHECK(original, 82);
    copy_handle(rights, 0, 0);
    if (alias) {
        U old = 0x12344321u;
        clear();
        result(ReleaseSemaphore(alias, 1, &old));
        note(old);
        poll(alias);
        poll(original);
    }
    clean();
}
static inline void mutex(U rights) {
    original = CreateMutexW(0, 1, 0);
    CHECK(original, 83);
    copy_handle(rights, 0, 0);
    if (alias) {
        clear();
        result(ReleaseMutex(alias));
        poll(alias);
    }
    clean();
}
