// The launcher opts into one private read-only medium. Only the broker
// opens it, after forking. No filename, fd or host mapping crosses IPC.
enum { MediaMax = 256 * 1024 * 1024 };
static const char *media_path;
// Optional launcher assignment of the one locked, scoped package. A
// package code identifies the release, it does not authenticate bytes.
static u16 assigned_package[38];
// Opt-in sequential cabinet verification is bounded independently of the
// ordinary metadata budget. The broker neither parses nor expands archives.
static int check_media, query_media, inspect_action;
enum { PackageBytes = 72 * 1024 * 1024, PackageCalls = 8192 };
static unsigned package_bytes, package_calls;
static int media_fd = -1;
static u32 media_length;
static void open_media(void) {
    long fd = open_private_fd(media_path, StateNoFollow | 0x800 | 0x80000);
    if (fd < 3)
        fail("open read-only package media", -fd);
    u8 st[256];
    unsigned mode = Audit == 0xc000003e ? 24 : 16;
    if (call(StatFd, fd, st, 0))
        fail("inspect package media", 0);
    reject_state_stdio(st);
    if (decode(st + mode, 4) != 0100400 ||
        decode(st + (mode == 24 ? 28 : 24), 4) != (u64)call(Owner, 0, 0, 0) ||
        decode(st + (mode == 24 ? 16 : 20), mode == 24 ? 8 : 4) != 1)
        fail("need a private owned regular media file (0400, one link)", 0);
    if (call(FileLock, fd, 1 | 4, 0) || call(StatFd, fd, st, 0))
        fail("package media lock or stat", 0);
    u64 size = decode(st + 48, 8);
    if (size < 1536 || size > MediaMax || size % 512)
        fail("invalid package media size", size);
    media_fd = fd;
    media_length = size;
}
static int service_read_allowed(unsigned owner, u32 request);
static int package_credit(unsigned n) {
    if (!n || n > VolumeBytes || n > PackageBytes - package_bytes || package_calls == PackageCalls)
        return 0;
    package_calls++;
    package_bytes += n;
    return 1;
}
// Bounded pre-load phase for the selected service or the isolated inspector.
// Seal it before PE parsing. No broker message can open this window.
static unsigned action_credit;
static int action_reads, start_installed, split_network;
static int action_reader(unsigned owner) {
    if (inspect_action)
        return action_reads && !owner && clients == 1;
    // Slot 2 is a separate service host or deferred job, never an MSI reader.
    return action_reads && owner == 1 && clients == (start_installed || split_network ? 3u : 2u);
}
static int action_inspection_allowed(unsigned owner, unsigned op) {
    if (!inspect_action || owner || clients != 1)
        return 0;
    return op == Diagnostic || (action_reader(owner) &&
           (op == ReadMedia || op == ReadPackage || op == SealActionMedia));
}
static u32 seal_action_media(unsigned owner) {
    if (!action_reader(owner))
        return 5;
    action_reads = 0;
    action_credit = 0;
    return 0;
}
static int package_budget(unsigned owner, unsigned n) {
    if (check_media && !owner && clients == 1)
        return package_credit(n);
    if (!action_reader(owner) || n > action_credit || !package_credit(n))
        return 0;
    action_credit -= n;
    return 1;
}
// The destination and offsets of cache reads are chosen entirely by
// the broker. They never use a worker-supplied address or file name.
static u32 media_read_exact(unsigned at, u8 *dst, unsigned n) {
    if (media_fd < 0 || !n || at > media_length || n > media_length - at)
        return 87;
    unsigned used = 0;
    while (used < n) {
        long got = sys(Pread, media_fd, (long)(dst + used), n - used, at + used, 0);
        if (got == -4)
            continue;
        if (got <= 0)
            return 30;
        used += got;
    }
    return 0;
}
static void read_media(unsigned owner, Message *m) {
    unsigned n = m->n, request = m->b;
    m->value = media_fd < 0 ? 2 : 87;
    m->n = m->b = 0;
    if (media_fd < 0 || !n || m->a > media_length || n > media_length - m->a)
        return;
    u8 *dst = m->data;
    if (m->op == ReadPackage) {
        if (request ? !(service_read_allowed(owner, request) && package_credit(n))
                    : !package_budget(owner, n)) {
            m->value = 5;
            return;
        }
        dst = transfer_bytes;
    } else if (n > sizeof(m->data))
        return;
    m->value = media_read_exact(m->a, dst, n);
    if (m->value)
        return;
    m->n = n;
    m->b = media_length;
}
