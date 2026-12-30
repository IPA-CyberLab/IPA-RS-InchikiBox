// During a modal call the host stack still owns the import frame. Wait
// on the existing broker deadline and input sources without unwinding
// that frame, polling, or putting a guest pointer into a wait request.
static int modal_wait(u64 deadline) {
    if (thread_memory != (1u << running) || deadline == ~0ul)
        return 0;
    Message wait = {.op = WaitBatch, .n = 16};
    encode(wait.data, 8, WINDOW_WAIT);
    encode(wait.data + 8, 8, deadline);
    u64 result = rpc(&wait);
    if (pool_wakeup(wait.c))
        return 1;
    if (wait.c == TimerWaitReady && timer_waiting) {
        collect_timer_apcs();
        return 1;
    }
    if (wait.c == ScWaitReady && sc_waiting) {
        sc_collect_local();
        return 1;
    }
    if (wait.c == PipeDeferred && wait.notices && collect_notices) {
        collect_notices(0);
        return 1; // Check again for a timer, cancellation or input.
    }
    if (result != 1 || wait.n != 8 || wait.c || wait.a)
        fail("invalid modal wait response", result);
    return 1;
}
static void timer_callback(u64 hwnd, u64 id, u64 proc) {
    access_at(proc, arm ? 4 : 1, X);
    call_guest4(proc, hwnd, TimerMessage, id, (u32)(uptime_ns() / 1000000));
}
