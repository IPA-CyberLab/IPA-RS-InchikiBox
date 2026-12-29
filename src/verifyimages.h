// Fixed ordering and sizes on two private pipes. Only the verifier can
// read the unpublished archive on behalf of this channel. The broker
// retains authority over dispatch, image names, quotas and publication.
enum { ReviewService = 1, ReviewProgram, ReviewPrefix, ReviewFinal, ReviewDone,
       ReviewMedia, GrantCache, StoreCache };
typedef struct {
    u64 serial;
    u32 available, job, program;
} ReviewPlan;
static int checked_range(unsigned start, unsigned n, unsigned total) {
    return start && start - 1 <= total && n && n <= total - (start - 1);
}
static unsigned review_packet(unsigned start, unsigned size, unsigned pos) {
    if (pos >= size || !start)
        return 0;
    unsigned room = ArchiveChunk - ((start - 1 + pos) % ArchivePage);
    return room < size - pos ? room : size - pos;
}
static void await_review(unsigned step) {
    u8 signal;
    if (!exact(Read, replies[0], &signal, 1))
        quit(255);
    if (!signal)
        quit(0);
    if (signal != step)
        quit(255);
}
static void answer_review(int ok) {
    u8 result = !!ok;
    if (!exact(Write, requests[1], &result, 1))
        quit(255);
    if (!result) {
        await_review(ReviewDone);
        quit(255);
    }
}
static _Noreturn void verify_streams(int program) {
    ReviewPlan plan;
    await_review(ReviewService);
    if (!exact(Read, replies[0], &plan, sizeof plan) || !(u32)plan.serial ||
        plan.available > archive_capacity ||
        !checked_range(plan.job, service_cache.bytes, plan.available) ||
        !checked_range(plan.program, deferred.bytes, plan.available))
        quit(255);
    volume_serial = plan.serial;
    u8 original[32] = {0}, digest[32];
    Sha256 hash;
    if (program) {
        answer_review(1); // accepted a bounded read plan, no image approval yet
    } else {
        sha256_begin(&hash);
        sha256_feed(&hash, service_cache.data, BorrowedCode);
        Sha256 prefix = hash;
        sha256_end(&prefix, original);
        sha256_feed(&hash, service_cache.data + BorrowedCode, service_cache.bytes - BorrowedCode);
        sha256_end(&hash, digest);
        answer_review(same_digest(digest, service_cache.expected));
    }
    // A window may be reused only after the broker's next request. The
    // last window of either image is withheld until its hash matches.
    for (unsigned step = ReviewProgram; step <= ReviewFinal; ++step) {
        if ((step == ReviewProgram) != program)
            continue;
        MemoryFile file = {.archive = step == ReviewProgram ? plan.program : plan.job,
                           .length = step == ReviewProgram ? deferred.bytes : service_cache.bytes};
        unsigned size = step == ReviewPrefix ? BorrowedCode : file.length;
        if (step == ReviewFinal)
            await_review(step);
        sha256_begin(&hash);
        unsigned difference = 0;
        for (unsigned pos = 0; pos < size;) {
            if (step != ReviewFinal)
                await_review(step);
            unsigned n = review_packet(file.archive, size, pos);
            u8 *out = service_cache.window;
            if (!n || archive_read_range(&file, pos, out, n, plan.available))
                answer_review(0);
            if (step == ReviewFinal) {
                for (unsigned i = 0; i < n; ++i)
                    difference |= out[i] ^ service_cache.data[pos + i];
            } else {
                sha256_feed(&hash, out, n);
                if (pos + n == size) {
                    sha256_end(&hash, digest);
                    if (!same_digest(digest, step == ReviewProgram ? deferred.digest : original))
                        answer_review(0);
                }
                answer_review(1);
            }
            pos += n;
        }
        if (step == ReviewFinal)
            answer_review(!difference);
    }
    await_review(ReviewDone);
    quit(255);
}
static int helper_status(VerifierPipe *peer, int *status, unsigned flags) {
    long usage[32] = {0};
    if (!peer->pid || sys(Wait4, peer->pid, (long)status, flags, (long)usage, 0) != peer->pid)
        return 0;
    report_helper((unsigned)(peer - reader), *status, usage);
    return 1;
}
#include "cachewriter.h"
#include "cachemedia.h"
static void start_helper(long owner, unsigned role) {
    if (!service_cache.bytes)
        return;
    if (role >= HelperCount || reader[role].pid ||
        (role >= MediaReader && (media_fd < 0 || !reader[0].pid || !reader[1].pid)) ||
        (role == CacheWriter && !reader[MediaReader].pid))
        fail("invalid installer helper", role);
    int from[2], to[2];
    if (service_cache.bytes <= FullExeLimit || service_cache.bytes > LargeExeLimit ||
        deferred.bytes <= LargeExeLimit || deferred.bytes > PagedExeLimit ||
        state_fd < 0 || !service_cache.window || !deferred.slot || clients != 5 || !service_cache.data ||
        call(Pipe2, from, 0, 0) || call(Pipe2, to, 0, 0))
        fail("installer verifier setup", 0);
    long pid = sys(Clone, 17, 0, 0, 0, 0);
    if (pid < 0)
        fail("installer verifier clone", -pid);
    if (pid) {
        call(Close, from[1], 0, 0);
        call(Close, to[0], 0, 0);
        reader[role] = (VerifierPipe){pid, from[0], to[1]};
        verifier.step = ReviewService;
        return;
    }
    if (!bind_parent(owner) || call(Prctl, 3, 0, 0))
        quit(255);
    worker = 1;
    own_delivery(Clients);
    replies[0] = to[0];
    requests[1] = from[1];
    call(Close, from[0], 0, 0);
    call(Close, to[1], 0, 0);
    for (unsigned i = 0; i < role; ++i) {
        call(Close, reader[i].in, 0, 0);
        call(Close, reader[i].out, 0, 0);
    }
    if (role && call(UnmapHost, service_cache.data, service_cache.bytes, 0))
        quit(255);
    // The broker closed the worker ends before opening the volume.
    for (unsigned j = 0; j < clients; ++j) {
        call(Close, channels[j].request[0], 0, 0);
        call(Close, channels[j].reply[1], 0, 0);
    }
    for (int fd = 0; fd < 3; fd++)
        call(Close, fd, 0, 0);
    // Linux mprotect(PROT_READ). No syscall can relax this after the filter.
    enum { ProtectHost = Audit == 0xc000003e ? 10 : 226 };
    if (role >= MediaReader) {
        int *incoming = role == MediaReader ? link_media.ack : link_media.ready;
        int *outgoing = role == MediaReader ? link_media.ready : link_media.ack;
        pair_input = incoming[0];
        pair_output = outgoing[1];
        if (call(Close, incoming[1], 0, 0) || call(Close, outgoing[0], 0, 0))
            quit(255);
        linked_archive = 1;
    }
    if (role == CacheWriter)
        store_media_batches();
    if (role == MediaReader) {
        int denied = state_fd;
        if (call(Close, denied, 0, 0))
            quit(255);
        state_fd = -1;
        source_reader = 1;
        restrict_syscalls();
        if (call(Pread, denied, 0, 0) != -1 || call(Pwrite, denied, 0, 0) != -1 ||
            call(DataSync, denied, 0, 0) != -1 || call(ProtectHost, service_cache.window, VolumeBytes, 1) != -1)
            quit(255);
        prepare_media_batches();
    }
    if (!role && call(ProtectHost, service_cache.data, service_cache.bytes, 1))
        quit(255);
    archive_reader = inspect_state = 1;
    restrict_syscalls();
    if (call(ProtectHost, service_cache.data, service_cache.bytes, 3) != -1)
        quit(255);
    verify_streams(role);
}
static void start_verifier(long owner) {
    start_helper(owner, 0);
    start_helper(owner, 1);
}
static void stop_reader(VerifierPipe *peer) {
    if (!peer->pid)
        return;
    u8 stop = 0;
    int status;
    if (!exact(Write, peer->out, &stop, sizeof stop) ||
        !helper_status(peer, &status, 0) || status)
        fail("installer verifier exit", (unsigned)(peer - reader));
    peer->pid = 0;
}
static void stop_verifier(void) {
    stop_reader(reader);
    stop_reader(reader + 1);
    stop_reader(reader + MediaReader);
    stop_reader(reader + CacheWriter);
}
static int review_signal(VerifierPipe *peer, u8 step, const ReviewPlan *plan) {
    u8 result;
    if (!peer->pid || !exact(Write, peer->out, &step, 1) ||
        (plan && !exact(Write, peer->out, (void *)plan, sizeof *plan)) ||
        !exact(Read, peer->in, &result, 1)) {
        int status = 0;
        if (helper_status(peer, &status, 1))
            fail("installer verifier death", status);
        fail("installer verifier protocol", step);
    }
    if (result != 1)
        verifier.failed = 1;
    return result == 1;
}
static int review_call(u8 step, const ReviewPlan *plan) {
    if (step != verifier.step || verifier.failed ||
        step < ReviewService || step > ReviewFinal || !!plan != (step == ReviewService))
        return 0;
    return review_signal(&reader[step == ReviewProgram], step, plan) &&
           (!plan || review_signal(reader + 1, step, plan));
}
static unsigned review_pages(unsigned start, unsigned length) {
    return ((start - 1) % ArchivePage + length + ArchivePage - 1) / ArchivePage;
}
static int review_begin(void) {
    ReviewPlan plan = {volume_serial, staged, install_candidate.archive, program_candidate.archive};
    if (archive_visits > ArchiveReads || !plan.serial || staged != prepared.value ||
        staged > archive_capacity || !checked_range(plan.job, service_cache.bytes, staged) ||
        !checked_range(plan.program, deferred.bytes, staged))
        return 0;
    // Reserve all visits up front. No extra read credit even if an
    // action is cancelled or the archive fails verification.
    unsigned visits = review_pages(plan.job, service_cache.bytes) +
                      review_pages(plan.job, BorrowedCode) +
                      review_pages(plan.program, deferred.bytes);
    if (visits > ArchiveReads - archive_visits || !review_call(ReviewService, &plan))
        return 0;
    archive_visits += visits;
    verifier.step = ReviewProgram;
    return 1;
}
static int review_program(unsigned pos, u8 *p, unsigned n) {
    if (verifier.failed || verifier.step != ReviewProgram || pos != verifier.pos ||
        !n || pos > deferred.bytes || n > deferred.bytes - pos)
        return 0;
    if (!verifier.left) {
        verifier.left = review_packet(program_candidate.archive, deferred.bytes, pos);
        if (!verifier.left || !review_call(ReviewProgram, 0))
            return 0;
        verifier.start = pos;
    }
    if (n > verifier.left)
        return 0;
    memcpy(p, service_cache.window + (pos - verifier.start), n);
    verifier.left -= n;
    verifier.pos += n;
    if (verifier.pos == deferred.bytes && !verifier.left) {
        stop_reader(reader + 1);
        verifier.step = ReviewPrefix;
    }
    return 1;
}
static int review_restore(void) {
    if (verifier.step != ReviewPrefix || verifier.pos != deferred.bytes || verifier.left)
        return 0;
    for (unsigned pos = 0; pos < BorrowedCode;) {
        unsigned n = review_packet(install_candidate.archive, BorrowedCode, pos);
        if (!n || !review_call(ReviewPrefix, 0))
            return 0;
        memcpy(service_cache.data + pos, service_cache.window, n);
        pos += n;
    }
    verifier.step = ReviewFinal;
    return 1;
}
static int review_final(void) {
    if (!service_cache.sealed || service_cache.borrowed || !approved[2].consumed ||
        !review_call(ReviewFinal, 0))
        return 0;
    verifier.step = ReviewDone;
    stop_verifier();
    return 1;
}
