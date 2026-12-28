// New Windows thread before/after the main thread. Serialize every call
// and record the status immediately, together with the returned path check.
#include "../assocwide/api.h"
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API int GetExitCodeThread(H, U *);
static W file[260];
static U length;
static void inspect(U tag) {
    W result[260];
    for (U i = 0; i <= length; ++i)
        result[i] = 81;
    SetLastError(MARK + tag);
    H instance = FindExecutableW(file, 0, result);
    U error = GetLastError();
    int exact = 1;
    for (U i = 0; i <= length; ++i)
        exact &= result[i] == file[i];
    note((Word)instance > 32 ? 1 : (U)(Word)instance);
    note(error);
    note(exact);
    note(!result[length]);
}
static U work(H data) {
    U start = (U)(Word)data;
    inspect(start);
    inspect(start + 1);
    return 37;
}
static void worker(U start) {
    U code;
    H thread = CreateThread(0, 0, work, (H)(Word)start, 0, 0);
    CHECK(thread && !WaitForSingleObject(thread, 8000), 2);
    CHECK(GetExitCodeThread(thread, &code) && code == 37 && CloseHandle(thread), 3);
}
void start(void) {
    length = GetModuleFileNameW(0, file, COUNT(file));
    CHECK(length && length < COUNT(file), 1);
    if (THREAD_FIRST) {
        worker(1);
        inspect(3);
    } else {
        inspect(1);
        worker(2);
    }
    inspect(4);
    worker(5);
    inspect(7);
    done();
}
