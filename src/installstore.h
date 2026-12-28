// A service can submit one checked manifest and append exact pages in
// order. Until commit only the private tail of the state file changes.
// No pending entry is linked into the guest directory tree.
static Message prepared;
static unsigned staged, stage_cost;
static u64 archive_limit;
static unsigned next_archive_size(void) {
    unsigned n = prepared.value - staged;
    return n > ArchiveChunk ? ArchiveChunk : n;
}
// Large-volume requests have a 30-second absolute bound. Only completing a
// full write batch or the final page earns another five seconds of idle
// time. Replays, malformed packets and a silent worker never earn credit.
static u64 archive_deadline(u64 now, u64 limit) {
    return now + 5000000000ul < limit ? now + 5000000000ul : limit;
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
    if (op == Write)
        return install_page && exact(op, fd, install_page, bytes);
    if (op != Read || !archive_pending || !archive_packet(fd, m) || staged % ArchiveChunk)
        return 0;
    unsigned row = staged / ArchivePage % ArchiveBatch;
    return bytes <= (ArchiveBatch - row) * ArchiveRow &&
           exact(op, fd, archive_pending + row * ArchiveRow, bytes);
}
static void clear_archive(void) {
    memset(&prepared, 0, sizeof(prepared));
    staged = 0;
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
static u32 archive_request(Message *m) {
    if (!archive_capacity || state_fd < 0 || archive_used || m->c)
        return 5;
    if (m->op == PrepareArchive) {
        if (prepared.a || !m->a)
            return 87;
        u32 status = deploy_volume(m);
        if (!status) {
            prepared = *m;
            staged = 0;
            archive_limit = scm.deadline + 25000000000ul;
        }
        return status;
    }
    if (!prepared.a || m->a != prepared.a)
        return 5;
    if (m->op == StageArchive) {
        unsigned n = next_archive_size();
        if (!n || m->n != n || m->b != staged)
            return 87;
        if (n > archive_capacity - stage_cost)
            return 1816;
        stage_cost += n;
        while (n) {
            unsigned bytes = n > ArchivePage ? ArchivePage : n;
            u32 error =
                archive_write(staged / ArchivePage, bytes, staged + bytes == prepared.value);
            if (error)
                return error;
            staged += bytes;
            n -= bytes;
        }
        if (staged == prepared.value || staged % (ArchivePage * ArchiveBatch) == 0)
            scm.deadline = archive_deadline(monotonic(), archive_limit);
        return 0;
    }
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
