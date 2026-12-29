// The loader serializes process and thread callbacks. This test uses a
// zero-duration poll inside DllMain, then joins only from the action.
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D GetCurrentThreadId(void);
API D WaitForSingleObject(Q, D);
API void Sleep(D);
API int GetExitCodeThread(Q, D *);
API int CloseHandle(Q);
static volatile D phase;
static D child;
static Q handle;
static D worker(void *p) {
    if (GetCurrentThreadId() != child || phase != 3 || p != &child)
        return 9;
    Sleep(1);
    phase = 4;
    return 57;
}
static int thread_notice(D reason) {
    if (reason == 1) {
        if (phase)
            return 0;
        phase = 1;
        handle = CreateThread(0, 65536, worker, &child, 0x10000, &child);
        if (!handle || !child || WaitForSingleObject(handle, 0) != 258 || phase != 1)
            return 0;
        phase = 2;
    } else if (reason == 2 && child == GetCurrentThreadId()) {
        phase = phase == 2 ? 3 : 99;
    } else if (reason == 3 && child == GetCurrentThreadId()) {
        phase = phase == 4 ? 5 : 98;
    }
    return 1;
}
static int join_worker(void) {
    D value;
    return WaitForSingleObject(handle, 5000) == 0 && GetExitCodeThread(handle, &value) &&
           value == 57 && phase == 5 && CloseHandle(handle);
}
