// A signal is coarser than a list of changed names. Re-arm the handle
// after a successful wait. All files live under this PE's working directory.
#include "../fdadd/api.h"
API H FindFirstChangeNotificationW(const W *, int, U);
API H FindFirstChangeNotificationA(const char *, int, U);
API int FindNextChangeNotification(H);
API int FindCloseChangeNotification(H);
API int GetHandleInformation(H, U *);
API U GetFileType(H);
#define Invalid ((H)~0ull)
static H h;
static inline void result_change(int ok) {
    U error = GetLastError();
    note(ok);
    note(error);
}
static inline H watch_at(const W *path, int subtree, U mask) {
    SetLastError(0x3333);
    H value = FindFirstChangeNotificationW(path, subtree, mask);
    result_change(value != Invalid);
    return value;
}
static inline void first(U mask, int subtree) {
    h = watch_at(ROOT, subtree, mask);
    CHECK(h != Invalid, 90);
}
static inline void sample(H target, U ms) {
    SetLastError(0x3443);
    U value = WaitForSingleObject(target, ms);
    note(value);
    note(GetLastError());
}
static inline void next_change(H target) {
    SetLastError(0x4114);
    result_change(FindNextChangeNotification(target));
}
static inline void end_watch(H target) {
    SetLastError(0x6116);
    result_change(FindCloseChangeNotification(target));
}
static inline void try_change(const W *path, U mask) {
    H value = watch_at(path, 0, mask);
    if (value != Invalid)
        end_watch(value);
}
