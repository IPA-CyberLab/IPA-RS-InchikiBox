// A service can submit one checked manifest and append exact pages in
// order. Until commit only the private tail of the state file changes.
// No pending entry is linked into the guest directory tree.
static Message prepared;
static unsigned staged, stage_cost, staged_cache;
static u64 archive_limit;
// Three full rereads of an image above 20 MiB would exhaust the
// independent 64 MiB archive quota. For that profile compare the first
// pass directly against the rows written by the broker. The image still
// has to match in full on readback for delivery and before publication.
typedef struct {
    unsigned first, length, compared, difference;
} ServiceComparison;
static ServiceComparison staged_service;
#include "installcache.h"
static int start_comparison(ServiceComparison *s, const Approval *a, const MemoryFile *file,
                            u64 total) {
    *s = (ServiceComparison){0};
    if (!a->reference || !file->archive || !a->bytes || a->bytes > LargeExeLimit ||
        file->length != a->bytes || !same_name(&a->name, &file->name) ||
        file->archive - 1 > total || file->length > total - (file->archive - 1))
        return 0;
    s->first = file->archive - 1;
    s->length = file->length;
    if (service_cache.data) {
        if (a != approved + 2 || a->bytes != service_cache.bytes ||
            a->reference != service_cache.data || service_cache.borrowed)
            return 0;
        if (!reader[0].pid || !reader[1].pid || verifier.pos || verifier.step != ReviewService || verifier.failed ||
            service_cache.filled || service_cache.sealed)
            return 0;
    }
    return 1;
}
static int compare_row(ServiceComparison *s, const Approval *a, unsigned pos, const u8 *row,
                       unsigned bytes) {
    if (!s->length || s->length != a->bytes || !a->reference || !bytes || bytes > ArchivePage)
        return 0;
    u64 start = pos, end = start + bytes;
    u64 limit = (u64)s->first + s->length;
    if (start >= limit || end <= s->first)
        return 1;
    if (start < s->first)
        start = s->first;
    if (end > limit)
        end = limit;
    if (start - s->first != s->compared)
        return 0;
    unsigned offset = start - pos, n = end - start;
    // Accumulate mismatches. The submitter learns no failing offset.
    if (service_cache.data) {
        if (a != approved + 2 || a->reference != service_cache.data ||
            !capture_service(s->compared, row + offset, n))
            return 0;
    } else {
        for (unsigned i = 0; i < n; ++i)
            s->difference |= row[offset + i] ^ a->reference[s->compared + i];
    }
    s->compared += n;
    return 1;
}
static int compared_service(const ServiceComparison *s, const MemoryFile *file) {
    return (!service_cache.data || captured_service()) && s->length && s->compared == s->length && !s->difference && file->archive &&
           s->first == file->archive - 1 && s->length == file->length;
}
static unsigned next_archive_size(void) {
    if (staged + staged_cache >= prepared.value)
        return 0;
    unsigned n = prepared.value - staged_cache - staged;
    unsigned capacity = submission ? SubmitPages * ArchivePage : ArchiveChunk;
    return n > capacity ? capacity : n;
}
// Large-volume requests have a 30-second absolute bound. Only completing a
// full write batch or the final page earns another five seconds of idle
// time. Replays, malformed packets and a silent worker never earn credit.
static u64 archive_deadline(u64 now, u64 limit) {
    return now + 5000000000ul < limit ? now + 5000000000ul : limit;
}
static int accept_manifest(int fd, const Message *m) {
    return !worker && !prepared.a && !m->c && !archive_used && state_fd >= 0 &&
           fd == channels[1].request[0] && installer_owner(1, m->a);
}
static int archive_packet(int fd, const Message *m) {
    return fd == channels[1].request[0] && installer_owner(1, m->a) && prepared.a == m->a &&
           !m->c && m->b == staged && m->n && m->n <= archive_capacity - stage_cost &&
           m->n == next_archive_size();
}
// Up to four pages with four reserved bytes between consecutive rows.
// The broker selects the destination from validated local progress. No
// worker-supplied offset, padding or CRC is trusted or persisted.
static int archive_wire(int op, int fd, const Message *m) {
    if (!m->n || m->n > ArchiveChunk)
        return 0;
    unsigned bytes = m->n + (m->n - 1) / ArchivePage * 4;
    unsigned capacity = submission ? SubmitPages * ArchivePage : ArchiveChunk;
    if (op == Write) {
        if (submission)
            return worker && fd == requests[1] && install_page == submission &&
                   submission_size == SubmitSize && bytes <= submission_size;
        return install_page && exact(op, fd, install_page, bytes);
    }
    if (op != Read || !archive_pending || !archive_packet(fd, m) || staged % capacity)
        return 0;
    unsigned row = staged / ArchivePage % archive_rows;
    if (bytes > (archive_rows - row) * ArchiveRow)
        return 0;
    u8 *target = archive_pending + row * ArchiveRow;
    if (!submission)
        return exact(op, fd, target, bytes);
    // Copy once. Even a worker racing the protocol can only affect the
    // untrusted bytes of its own payload. Length, position and authority
    // come from the private packet. CRC, comparison, hashing and writes
    // always operate on the snapshot and never revisit the shared frame.
    if (worker || submission_size != SubmitSize || bytes > submission_size)
        return 0;
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    memcpy(target, submission, bytes);
    return 1;
}
static void clear_archive(void) {
    installed_args = (ScArgView){0};
    if (prepared.n > FileBytes)
        memset(service_manifest, 0, sizeof(service_manifest));
    memset(&prepared, 0, sizeof(prepared));
    staged_service = (ServiceComparison){0};
    staged = staged_cache = 0;
    archive_limit = 0;
}
static u32 publish_archive(void) {
    prepared.c = 1;
    u32 status = deploy_volume(&prepared);
    clear_archive();
    if (!status) {
        state_save();
        net_host.installed = 1;
        // The worker cannot reply while the broker is synchronizing the
        // published generation. Start the bounded acknowledgement wait now.
        scm.deadline = monotonic() + 5000000000ul;
    }
    return status;
}
#include "installlaunch.h"
#include "deferprogram.h"
// Only the committed length of the checked media is eligible. Advance
// by a bounded group of full frames, with no guest data on the wire.
// An incomplete last CAB page stays private until the cache fills it.
static u32 cache_archive(Message *m) {
    if (!staged_cache || m->n || m->value || m->b != staged ||
        staged_cache != media_length || staged < prepared.value - staged_cache ||
        staged >= prepared.value || !archive_pending || media_fd < 0)
        return 87;
    unsigned first = prepared.value - staged_cache;
    unsigned n = cache_span(staged, prepared.value);
    if (n > archive_capacity - stage_cost)
        return 1816;
    if (monotonic() >= scm.deadline)
        return 1460;
    stage_cost += n;
    if (reader[MediaReader].pid && n >= ArchiveChunk) {
        u32 error = cache_full_batch(first);
        if (error) {
            clear_archive();
            return error;
        }
        if (monotonic() >= scm.deadline) {
            clear_archive();
            return 1460;
        }
        staged += n;
        n = 0;
    }
    while (n) {
        unsigned page = staged / ArchivePage, skip = staged % ArchivePage;
        unsigned bytes = n > ArchivePage - skip ? ArchivePage - skip : n;
        u8 *dst = archive_pending + (page % archive_rows) * ArchiveRow + skip;
        u32 err = media_read_exact(staged - first, dst, bytes);
        if (!err)
            err = archive_write(page, skip + bytes, staged + bytes == prepared.value);
        if (err) {
            clear_archive();
            return err;
        }
        staged += bytes;
        n -= bytes;
    }
    m->b = staged;
    if (staged == prepared.value) {
        stop_reader(reader + MediaReader);
        stop_reader(reader + CacheWriter);
    }
    if (staged == prepared.value || staged % (ArchivePage * ArchiveBatch) == 0)
        scm.deadline = archive_deadline(monotonic(), archive_limit);
    return 0;
}
static u32 archive_request(Message *m) {
    if (!archive_capacity || state_fd < 0 || archive_used || m->c)
        return 5;
    if (m->op == PrepareArchive) {
        if (prepared.a || !m->a)
            return 87;
        unsigned cache = 0;
        u32 status = validate_volume(m, &cache);
        if (!status) {
            if (cache && media_fd < 0)
                return 5;
            staged_service = (ServiceComparison){0};
            if (start_installed && approved[2].bytes > FullExeLimit &&
                !start_comparison(&staged_service, approved + 2, &install_candidate, m->value))
                return 193;
            prepared = *m;
            staged = 0;
            staged_cache = cache;
            archive_limit = scm.deadline + 25000000000ul;
        }
        return status;
    }
    if (!prepared.a || m->a != prepared.a)
        return 5;
    if (m->op == CacheArchive)
        return cache_archive(m);
    if (m->op == StageArchive) {
        unsigned n = next_archive_size();
        if (!n || m->n != n || m->b != staged)
            return 87;
        if (n > archive_capacity - stage_cost)
            return 1816;
        stage_cost += n;
        while (n) {
            unsigned bytes = n > ArchivePage ? ArchivePage : n;
            if (bytes == ArchivePage || !staged_cache) {
                u32 error =
                    archive_write(staged / ArchivePage, bytes, staged + bytes == prepared.value);
                if (error)
                    return error;
            }
            if (staged_service.length) {
                unsigned row = staged / ArchivePage % archive_rows;
                if (!compare_row(&staged_service, approved + 2, staged,
                                 archive_pending + row * ArchiveRow, bytes))
                    return 193;
            }
            staged += bytes;
            n -= bytes;
        }
        if (staged == prepared.value || staged % (ArchivePage * ArchiveBatch) == 0)
            scm.deadline = archive_deadline(monotonic(), archive_limit);
        return 0;
    }
    if (deferred.slot && program_phase != ProgramComplete)
        return 5;
    if (m->op != CommitArchive || m->n || m->b || prepared.value != staged)
        return 87;
    // Revalidate names, capacity, parent directories and collisions after
    // the last byte has arrived. state_save flushes pages before publication.
    if (monotonic() >= scm.deadline)
        return 1460;
    if (start_installed) {
        u32 status = install_begin();
        if (status)
            clear_archive();
        return status;
    }
    return publish_archive();
}
