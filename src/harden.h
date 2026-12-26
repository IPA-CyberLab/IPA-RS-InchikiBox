// The trusted launcher can name a pinned input as /proc/self/fd/N. Read
// such inputs first, then discard every non-stdio descriptor before clone.
enum {
    CloseRange = 436,
    HostPid = Audit == 0xc000003e ? 39 : 172,
    HostParent = Audit == 0xc000003e ? 110 : 173
};
static int prepare_process(void) {
    u64 no_core[2] = {0, 0};
    return !call(Prctl, 38, 1, 0) && !call(Prctl, 4, 0, 0) && !call(Prctl, 3, 0, 0) &&
           !call(Limit, 0, 4, no_core);
}
static int close_extra_files(void) {
    return !call(CloseRange, 3, ~0u, 0);
}
// Re-read the parent after arming the signal. If it already exited the
// new process must stop before accepting any requests.
static int bind_parent(long expected) {
    int signal = 0;
    return expected > 0 && !call(Prctl, 1, 9, 0) && !call(Prctl, 2, &signal, 0) && signal == 9 &&
           call(HostParent, 0, 0, 0) == expected;
}
