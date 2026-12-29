// A storage broker for complete, unpublished cache batches only. This
// process never executes guest code. It holds no media or guest descriptors.
// The first filter limits it to the archive tail and the control pipes.
// A second filter narrows writes to the exact validated cache interval
// before the first byte. Neither filter admits writes to the state slots.
enum { CacheFrame = ArchiveBurst * ArchiveRow };
static int cache_filter(int input, int output, int state, const u8 *page,
                        unsigned first, unsigned last, int setup) {
    if (input < 3 || output < 3 || state < 3 || input == output || input == state ||
        output == state || !page || first < StateBytes || last < first ||
        archive_size() < CacheFrame || last > StateBytes + archive_size() - CacheFrame)
        return 0;
    if (linked_archive &&
        (pair_input < 3 || pair_output < 3 || pair_input == pair_output ||
         pair_input == input || pair_input == output || pair_input == state ||
         pair_output == input || pair_output == output || pair_output == state))
        return 0;
    // Linux seccomp_data on little-endian LP64. Require a single fixed
    // source, full length and a bounded nonnegative 64-bit file offset.
    struct instruction {
        u16 code;
        u8 yes, no;
        u32 k;
    };
#define C_LOAD(off) {32, 0, 0, (off)}
#define C_DENY {6, 0, 0, 0x50001}
#define C_ALLOW {6, 0, 0, 0x7fff0000}
#define C_EQ(v) {21, 1, 0, (v)}, C_DENY
#define C_PIPE(op, fd, peer)                                                                      \
    {21, 0, 5, (op)}, C_LOAD(16), {21, 2, 0, (unsigned)(fd)},                                     \
    C_EQ((unsigned)(linked_archive ? (peer) : (fd))), C_ALLOW
    struct instruction filter[] = {
        C_LOAD(4), {21, 1, 0, Audit}, {6, 0, 0, 0},
        C_LOAD(0), {21, 0, 1, Exit}, C_ALLOW,
        C_PIPE(Read, input, pair_input),
        C_PIPE(Write, output, pair_output),
        // Only the initial filter permits adding further restrictions.
        {21, 0, 7, Prctl}, C_LOAD(16), C_EQ(22), C_LOAD(24), C_EQ(2),
        {6, 0, 0, setup ? 0x7fff0000u : 0x50001u},
        C_EQ(Pwrite), C_LOAD(16), C_EQ((unsigned)state), C_LOAD(20), C_EQ(0),
        C_LOAD(24), C_EQ((u32)(u64)page), C_LOAD(28), C_EQ((u64)page >> 32),
        C_LOAD(32), C_EQ(CacheFrame), C_LOAD(36), C_EQ(0),
        C_LOAD(44), C_EQ(0), C_LOAD(40),
        {53, 1, 0, first}, C_DENY, {37, 0, 1, last}, C_DENY, C_ALLOW};
#undef C_PIPE
#undef C_EQ
#undef C_ALLOW
#undef C_DENY
#undef C_LOAD
    struct {
        u16 count;
        struct instruction *code;
    } prog = {sizeof filter / sizeof *filter, filter};
    return (!setup || !call(Prctl, 38, 1, 0)) && !call(Prctl, 22, 2, &prog);
}
static int cache_limits(unsigned base, unsigned total, unsigned minimum,
                        unsigned *first, unsigned *last) {
    if (base < minimum || !minimum || base > archive_capacity || total > archive_capacity - base)
        return 0;
    unsigned start = (base + ArchiveChunk - 1) / ArchiveChunk;
    unsigned end = (base + total) / ArchiveChunk;
    if (end <= start)
        return 0;
    *first = StateBytes + start * CacheFrame;
    *last = StateBytes + (end - 1) * CacheFrame;
    return 1;
}
static _Noreturn void store_media_batches(void) {
    unsigned minimum = service_cache.bytes + deferred.bytes;
    unsigned first, last;
    u8 *data = service_cache.window;
    int in = replies[0], out = requests[1], fd = state_fd;
    if (minimum >= archive_capacity || call(Close, media_fd, 0, 0) ||
        call(ProtectDelivery, data, CacheFrame, 1) ||
        !cache_limits(minimum, archive_capacity - minimum, minimum, &first, &last) ||
        !cache_filter(in, out, fd, data, first, last, 1))
        quit(255);
    if (call(Read, fd, 0, 0) != -1 || call(Write, fd, 0, 0) != -1 ||
        call(Pread, fd, 0, 0) != -1 || call(DataSync, fd, 0, 0) != -1 ||
        call(ProtectDelivery, data, CacheFrame, 3) != -1 ||
        call(OpenAt, -100, "/", 0) != -1 || call(Socket, 2, 1, 0) != -1)
        quit(255);
    await_review(GrantCache);
    unsigned base;
    if (!exact(Read, in, &base, sizeof base) ||
        !cache_limits(base, media_length, minimum, &first, &last) ||
        !cache_filter(in, out, fd, data, first, last, 0))
        quit(255);
    answer_review(1);
    unsigned pos = first, offset = (first - StateBytes) / CacheFrame * ArchiveChunk;
    while (pos <= last) {
        await_review(StoreCache);
        unsigned count = media_window(offset, base + media_length) / ArchiveChunk;
        if (!count || count - 1 > (last - pos) / CacheFrame)
            quit(255);
        for (unsigned i = 0; i < count; ++i) {
            u8 ready = 0, complete = 0;
            if (!exact(Read, pair_input, &ready, 1))
                quit(255);
            __atomic_thread_fence(__ATOMIC_ACQUIRE);
            if (ready == 1) {
                long done;
                do
                    done = sys(Pwrite, fd, (long)data, CacheFrame, pos, 0);
                while (done == -4);
                complete = done == CacheFrame;
            }
            __atomic_thread_fence(__ATOMIC_RELEASE);
            if (!exact(Write, pair_output, &complete, 1))
                quit(255);
            if (!complete)
                answer_review(0);
            pos += CacheFrame;
            offset += ArchiveChunk;
        }
        answer_review(1);
    }
    await_review(ReviewDone);
    quit(255);
}
static int handoff_cache(unsigned first) {
    VerifierPipe *dest = reader + CacheWriter;
    unsigned low, high;
    if (!dest->pid || archive_used || !prepared.a || staged < first ||
        !cache_limits(first, media_length, service_cache.bytes + deferred.bytes, &low, &high))
        return 0;
    unsigned position = StateBytes + staged / ArchiveChunk * CacheFrame;
    if (position < low || position > high)
        return 0;
    u8 grant = GrantCache, store = StoreCache, result;
    if (position == low &&
        (!exact(Write, dest->out, &grant, 1) || !exact(Write, dest->out, &first, sizeof first) ||
         !exact(Read, dest->in, &result, 1) || result != 1))
        return 0;
    __atomic_thread_fence(__ATOMIC_RELEASE);
    return exact(Write, dest->out, &store, 1);
}
