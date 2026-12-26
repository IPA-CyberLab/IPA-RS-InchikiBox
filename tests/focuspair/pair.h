API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API H GetForegroundWindow(void);
API U GetWindowThreadProcessId(H, U *);
static H done;
static void coordinate(const Class *c) {
    SetLastError(0);
    H ready = CreateEventW(0, 1, 0, L"入力窓の準備");
    U follower = GetLastError() == 183;
    done = CreateEventW(0, 1, 0, L"入力窓の終了");
    if (!ready || !done)
        ExitProcess(10);
    if (!follower) {
        H w = CreateWindowExW(0, c->name, L"前面", 0x80000000, 0, 0, 48, 36, 0, 0, c->instance, 0);
        if (!w)
            ExitProcess(11);
        ShowWindow(w, 5);
        if (GetActiveWindow() != w || GetForegroundWindow() != w || GetFocus() != w)
            ExitProcess(12);
        if (!SetEvent(ready) || WaitForSingleObject(done, 5000))
            ExitProcess(13);
        if (GetForegroundWindow() != w || GetFocus() != w)
            ExitProcess(14);
        if (!DestroyWindow(w))
            ExitProcess(15);
        ExitProcess(0);
    }
    if (WaitForSingleObject(ready, 5000))
        ExitProcess(16);
    H other = GetForegroundWindow();
    if (!other || GetActiveWindow() || GetFocus())
        ExitProcess(17);
    info.bytes = sizeof info;
    U tid = GetWindowThreadProcessId(other, 0);
    if (!tid || tid == GetCurrentThreadId() || !GetGUIThreadInfo(tid, &info) ||
        info.active != other || info.focus != other)
        ExitProcess(18);
    if (!GetGUIThreadInfo(0, &info) || info.active != other || info.focus != other)
        ExitProcess(19);
    if (SetFocus(other) || GetFocus() || GetActiveWindow())
        ExitProcess(20);
    CloseHandle(ready);
}
