// This PE creates a fresh, disposable per-user fixture and refuses to
// use a pre-existing key. Never touch any other registry value or process.
#include "../ntkeys/api.h"
typedef unsigned long long Q;
API U RegNotifyChangeKeyValue(H, int, U, H, int);
API H CreateEventW(H, int, int, const W *);
API int ResetEvent(H);
API int SetEvent(H);
API H CreateThread(H, Q, U (*)(H), H, U, U *);
API U SleepEx(U, int);
API U WaitForSingleObject(H, U);
API int CloseHandle(H);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API H GetCurrentProcess(void);
API int GetExitCodeThread(H, U *);
enum { Name = 1, Attributes = 2, LastSet = 4, Security = 8, Independent = 0x10000000, Notify = 16 };
#define Branch L"受信箱"
#define EntryName L"順番"
#define CHECK(expr, n)                                                                             \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
static H signal, second, other;
static inline H event(int ready) {
    H h = CreateEventW(0, 1, ready, 0);
    CHECK(h, 61);
    return h;
}
static inline void drop(H h) {
    CHECK(CloseHandle(h), 62);
}
static inline H reopen(U rights) {
    H h = 0;
    CHECK(!RegOpenKeyExW(ROOT, path, 0, rights, &h) && h, 63);
    return h;
}
static inline H branch(H parent, const W *name) {
    H h = 0;
    U created = 0;
    CHECK(!RegCreateKeyExW(parent, name, 0, 0, 0, ALL, 0, &h, &created) && h && created == 1, 64);
    return h;
}
static inline void shut(H h) {
    CHECK(!RegCloseKey(h), 65);
}
static inline void gone(H parent, const W *name) {
    CHECK(!RegDeleteKeyW(parent, name), 66);
}
static inline void write_value(H key, U value) {
    CHECK(!RegSetValueExW(key, EntryName, 0, 4, &value, 4), 67);
}
static inline U observe(H key, int tree, U flags, H e, int async) {
    SetLastError(0x5247);
    U result = RegNotifyChangeKeyValue(key, tree, flags, e, async);
    U last = GetLastError();
    note(result);
    note(last);
    return result;
}
static inline void subscribe(H key, U flags) {
    observe(key, 0, flags, signal, 1);
}
static inline void sample(H h, U ms) {
    note(WaitForSingleObject(h, ms));
}
static inline void reset(H h) {
    CHECK(ResetEvent(h), 68);
}
static inline void complete(void) {
    if (second)
        drop(second);
    if (signal)
        drop(signal);
    finish();
}
static inline H fork_thread(U (*entry)(H), Q arg) {
    U id;
    H thread = CreateThread(0, 0, entry, (H)arg, 0, &id);
    CHECK(thread && id, 69);
    return thread;
}
static inline void join_thread(H job) {
    U code;
    CHECK(!WaitForSingleObject(job, 2000) && GetExitCodeThread(job, &code), 70);
    note(code);
    drop(job);
}
static inline U __attribute__((aligned(16))) watch_thread(H arg) {
    return RegNotifyChangeKeyValue(root, 0, (U)(Q)arg, signal, 1);
}
static inline U __attribute__((aligned(16))) change_thread(H arg) {
    SleepEx(75, 0);
    U data = 81;
    return RegSetValueExW(arg, EntryName, 0, 4, &data, 4);
}
