// The trusted launcher can name a pinned input as /proc/self/fd/N. Read
// such inputs first, then discard every non-stdio descriptor before clone.
enum {
    CloseRange = 436,
    HostCapGet = Audit == 0xc000003e ? 125 : 90,
    HostCapSet = Audit == 0xc000003e ? 126 : 91,
    HostCapVersion = 0x20080522,
    HostPid = Audit == 0xc000003e ? 39 : 172,
    HostParent = Audit == 0xc000003e ? 110 : 173
};
// AT_PAGESZ is in the kernel-provided auxiliary vector, immediately
// following the terminating NULL of envp. Read it before erasing envp.
static inline unsigned initial_page_size(const u64 *initial) {
    const u64 *aux = initial + initial[0] + 2;
    while (*aux)
        aux++;
    for (aux++; aux[0]; aux += 2)
        if (aux[0] == 6)
            return aux[1] == 4096 || aux[1] == 16384 || aux[1] == 65536 ? aux[1] : 0;
    return 0;
}
// Return only complete host pages inside the named role's ELF section.
static inline u64 covered_host_pages(u64 *base, u64 limit, unsigned page_size) {
    u64 mask = page_size - 1;
    if (*base > ~mask)
        return 0;
    *base = (*base + mask) & ~mask;
    u64 end = limit & ~mask;
    return end > *base ? end - *base : 0;
}
// These freestanding Linux entry points receive argc, argv and envp on
// the initial stack. No host environment variable belongs to the guest.
// Clear the kernel-supplied string storage as well as the pointer array
// before a worker or ordinary seat process can inherit it. Stop at the
// envp terminator and preserve argv and the auxiliary vector.
static inline void discard_host_environment(u64 *initial) {
    volatile u64 *env = initial + initial[0] + 2;
    while (*env) {
        volatile u8 *text = (volatile u8 *)*env;
        while (*text)
            *text++ = 0;
        *env++ = 0;
    }
}
// Linux capability ABI v3, current thread, two 32-bit triples of
// effective, permitted and inheritable bits. An empty permitted set
// also forces the ambient set to be empty. No exec occurs in a worker.
static int host_capabilities(void) {
    u32 header[2] = {HostCapVersion, 0};
    u32 bits[6] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    if (call(HostCapGet, header, bits, 0) || header[0] != HostCapVersion)
        return -1;
    for (unsigned i = 0; i < 6; i++)
        if (bits[i])
            return 1;
    return 0;
}
static int relinquish_capabilities(void) {
    int held = host_capabilities();
    if (held <= 0)
        return held == 0;
    u32 header[2] = {HostCapVersion, 0}, empty[6] = {0};
    return !call(HostCapSet, header, empty, 0) && host_capabilities() == 0;
}
static int prepare_process(void) {
    u64 no_core[2] = {0, 0};
    return !call(Prctl, 38, 1, 0) && call(Prctl, 39, 0, 0) == 1 &&
           relinquish_capabilities() && !call(Prctl, 4, 0, 0) && !call(Prctl, 3, 0, 0) &&
           !call(Limit, 0, 4, no_core);
}
static int close_extra_files(void) {
    return !call(CloseRange, 3, ~0u, 0);
}
// Never relax a stricter soft or hard limit inherited from the launcher.
static int cap_resource(unsigned which, u64 cap) {
    u64 current[2];
    if (sys(Limit, 0, which, 0, (long)current, 0))
        return 0;
    if (current[0] < cap)
        cap = current[0];
    if (current[1] < cap)
        cap = current[1];
    u64 limit[2] = {cap, cap};
    // Verify both limits before creating workers. A virtualized kernel
    // reporting success without applying the requested cap is unusable.
    if (call(Limit, 0, which, limit) || sys(Limit, 0, which, 0, (long)current, 0))
        return 0;
    return current[0] <= cap && current[1] <= cap;
}
// Re-read the parent after arming the signal. If it already exited the
// new process must stop before accepting any requests.
static int bind_parent(long expected) {
    int signal = 0;
    return expected > 0 && !call(Prctl, 1, 9, 0) && !call(Prctl, 2, &signal, 0) && signal == 9 &&
           call(HostParent, 0, 0, 0) == expected;
}
