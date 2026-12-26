// All launchers take paths and three standard descriptors. No other host
// handle is part of the ABI. Apply this before opening data or spawning.
enum {
    CloseRange = 436,
    HostPid = Audit == 0xc000003e ? 39 : 172,
    HostParent = Audit == 0xc000003e ? 110 : 173
};
static int prepare_process(void) {
    u64 no_core[2] = {0, 0};
    return !call(Prctl, 38, 1, 0) && !call(Prctl, 4, 0, 0) && !call(Prctl, 3, 0, 0) &&
           !call(Limit, 0, 4, no_core) && !call(CloseRange, 3, ~0u, 0);
}
// Re-read the parent after arming the signal. If it already exited the
// new process must stop before accepting any requests.
static int bind_parent(long expected) {
    int signal = 0;
    return expected > 0 && !call(Prctl, 1, 9, 0) && !call(Prctl, 2, &signal, 0) && signal == 9 &&
           call(HostParent, 0, 0, 0) == expected;
}
