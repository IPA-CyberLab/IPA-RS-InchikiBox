// Emit the numeric trace even on cleanup failure. Report MSI handle
// errors separately from failure to remove the fixture. Only retry
// transient file sharing or lock conflicts, for a bounded time.
API D GetLastError(void);
API void Sleep(D);
static void finish_probe(const W *path, D close) {
    CoUninitialize();
    if (close)
        finish(10000 + close);
    for (D attempt = 0; attempt <= 40; ++attempt) {
        if (DeleteFileW(path))
            finish(0);
        D error = GetLastError();
        if (attempt == 40 || (error != 32 && error != 33))
            finish(20000 + error);
        Sleep(25);
    }
}
