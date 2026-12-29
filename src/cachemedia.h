// Large per-machine installs can have a cache much larger than the
// executable images. This helper receives only the locked source and
// private control and handoff pipes. It cannot open another file or access the state
// descriptor. Only the broker can select a cache interval and publish state.
typedef struct {
    u64 serial;
    u32 offset, source;
} MediaBatch;
static int media_batch_valid(const MediaBatch *b, const MediaBatch *last,
                             unsigned total, unsigned capacity) {
    if (!b->serial || !b->offset || b->offset % ArchiveChunk || b->offset < b->source ||
        b->source > total || total - b->source < ArchiveChunk ||
        b->offset > capacity || total - b->source > capacity - b->offset)
        return 0;
    if (!last->serial)
        return b->offset > b->source && b->source < ArchiveChunk;
    return last->serial == b->serial && b->source >= ArchiveChunk &&
           b->source - ArchiveChunk == last->source && b->offset - ArchiveChunk == last->offset;
}
static int send_media_frame(const MediaBatch *part) {
    u8 ready = 1, stored;
    for (unsigned row = 0; row < ArchiveBurst; ++row) {
        unsigned page = part->offset / ArchivePage + row;
        u8 *p = service_cache.window + row * ArchiveRow;
        if (media_read_exact(part->source + row * ArchivePage, p, ArchivePage)) {
            ready = 0;
            break;
        }
        encode(p + ArchivePage, 4, archive_crc(page, p));
    }
    __atomic_thread_fence(__ATOMIC_RELEASE);
    if (!exact(Write, pair_output, &ready, 1) || !exact(Read, pair_input, &stored, 1))
        quit(255);
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    return ready && stored == 1;
}
static _Noreturn void prepare_media_batches(void) {
    MediaBatch last = {0};
    for (;;) {
        await_review(ReviewMedia);
        MediaBatch part;
        if (!exact(Read, replies[0], &part, sizeof part) ||
            !media_batch_valid(&part, &last, media_length, archive_capacity))
            quit(255);
        volume_serial = part.serial;
        unsigned end = part.offset - part.source + media_length;
        unsigned frames = media_window(part.offset, end) / ArchiveChunk;
        if (!frames)
            quit(255);
        for (unsigned i = 0; i < frames; ++i) {
            if (!send_media_frame(&part))
                answer_review(0);
            last = part;
            part.offset += ArchiveChunk;
            part.source += ArchiveChunk;
        }
        answer_review(1);
    }
}
static unsigned cache_span(unsigned pos, unsigned total) {
    return reader[MediaReader].pid ? media_window(pos, total) : archive_cache_step(pos, total);
}
// Only whole frames can be delegated. The broker handles the payload
// boundary page itself and retains all quota and deadline decisions.
static u32 cache_full_batch(unsigned first) {
    VerifierPipe *peer = reader + MediaReader;
    if (!peer->pid || verifier.failed || !service_cache.window || archive_rows != ArchiveBurst ||
        archive_pending != service_cache.window || staged < first || staged % ArchiveChunk ||
        prepared.value - staged < ArchiveChunk || verifier.step != ReviewService || verifier.pos)
        return 13;
    if (!handoff_cache(first))
        fail("cache output interval", 0);
    MediaBatch part = {volume_serial, staged, staged - first};
    u8 request = ReviewMedia, received = 0, written = 0;
    if (!exact(Write, peer->out, &request, 1) || !exact(Write, peer->out, &part, sizeof part) ||
        !exact(Read, peer->in, &received, 1) || !exact(Read, reader[CacheWriter].in, &written, 1)) {
        int status;
        if (helper_status(peer, &status, 1))
            fail("cache reader exit", status);
        if (helper_status(reader + CacheWriter, &status, 1))
            fail("cache writer exit", status);
        fail("cache completion", 0);
    }
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if (received != 1 || written != 1) {
        verifier.failed = 1;
        return 29;
    }
    return 0;
}
