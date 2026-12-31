#include "cabinet.h"
#include "cfbsweep.h"
static Cabinet *install_cabinet;
static CfbSweep *install_sweep;
static u32 msi_package_fetch(void *arg, u32 offset, u8 *out, u32 n) {
    (void)arg;
    Message m = {.op = ReadPackage, .a = offset, .b = package_request, .n = n};
    if (n > VolumeBytes || rpc(&m) || m.n != n)
        return 0;
    memcpy(out, transfer_bytes, n);
    return m.b;
}
static u32 msi_sweep(void *arg, unsigned start, u8 *dest, unsigned n) {
    return cf_sweep_read(arg, start, dest, n) ? 0 : CabIo;
}
static u32 msi_block(void *p, unsigned offset, const u8 *data, unsigned length) {
    if (offset > FileBytes || length > FileBytes - offset)
        return CabBad;
    memcpy((u8 *)p + offset, data, length);
    return 0;
}
static u32 msi_small_cabinet(void *src, unsigned offset, u8 *out, unsigned n) {
    MsiExternalStream *stream = src;
    return msi_stream_piece(msi_external, stream - msi_external->streams, offset, out, n);
}
static u32 msi_vfs_cabinet(Cabinet *cab, Cfb *c, const u16 *encoded, unsigned n) {
    const CfbStream *item = 0;
    for (unsigned i = 0; i < c->count; i++) {
        const CfbStream *s = c->stream + i;
        if (decode(s->name + 64, 2) != 2 * n + 2)
            continue;
        unsigned j = 0;
        while (j < n && decode(s->name + 2 * j, 2) == encoded[j])
            j++;
        if (j == n)
            item = s;
    }
    if (!item)
        return CabBad;
    return cab_open(cab, cab_memory, c->data + item->offset, item->size);
}
static u32 msi_cabinet_files(MsiPlan *p, int verify) {
    Cabinet *cab = install_cabinet;
    if (!cab)
        return 8;
    if (!verify && !p->archive && p->bytes > FileBytes)
        return 50;
    MsiText key = msi_field(p, p->media, 0, 3);
    if (key.n < 2 || key.s[0] != '#')
        return 50;
    u16 encoded[31];
    unsigned n = msi_encoded((MsiText){key.s + 1, key.n - 1}, encoded, 0);
    if (!n)
        return MsiInvalid;
    u32 code;
    if (verify || p->session->index == MsiBooks) {
        unsigned source = 0, size = 0;
        code = msi_stream_source(msi_external, encoded, n, &source, &size);
        if (code)
            return code;
        if (!source)
            return 1603;
        MsiExternalStream *stream = msi_external->streams + (source - MsiLocalStreams - 1);
        if ((verify || p->archive) && size >= 4096) {
            if (!install_sweep)
                return 8;
            if (!cf_sweep_begin(install_sweep, &msi_external->cf, &stream->chain, size,
                                msi_package_fetch, 0))
                return MsiInvalid;
            code = cab_open(cab, msi_sweep, install_sweep, size);
        } else
            code = cab_open(cab, msi_small_cabinet, stream, size);
    } else {
        code = msi_vfs_cabinet(cab, &p->db->book, encoded, n);
    }
    if (code)
        return code == CabUnknown ? 50 : 1603;
    if (cab->count != p->files->rows || cab->unpacked != p->bytes)
        return 1603;
    for (unsigned r = 0; r < p->files->rows; r++) {
        unsigned seq = msi_int(p->files, r, 7);
        if (!seq || seq > cab->count)
            return 1603;
        const CabMember *m = cab->members + seq - 1;
        MsiText id = msi_field(p, p->files, r, 0);
        if (m->length != (unsigned)msi_int(p->files, r, 3) || id.n > CabName)
            return 1603;
        const u8 *name = cab->head + m->key;
        for (unsigned i = 0; i < id.n; i++)
            if (!name[i] || name[i] != id.s[i])
                return 1603;
        if (name[id.n])
            return 1603;
    }
    return 0;
}
static u32 msi_open_cabinet(MsiPlan *p) {
    u32 err = msi_cabinet_files(p, 0);
    if (err || p->archive)
        return err;
    return cab_extract(install_cabinet, msi_block, p->content) ? 1603 : 0;
}
static u32 msi_discard(void *arg, unsigned offset, const u8 *data, unsigned n) {
    unsigned *total = arg;
    (void)data;
    if (offset != *total || n > CabLimit - offset)
        return CabBad;
    *total += n;
    return 0;
}
static u32 msi_media_members(MsiPlan *plan) {
    MsiData *db = plan->db;
    plan->media = msi_table(db, MSI_LITERAL("Media"));
    plan->files = msi_table(db, MSI_LITERAL("File"));
    u32 err = msi_catalog_load(msi_external, db, plan->media);
    if (!err)
        err = msi_catalog_load(msi_external, db, plan->files);
    if (err)
        return err;
    if (!msi_columns(plan->media, "DiskId LastSequence DiskPrompt Cabinet VolumeLabel Source", 3,
                     1) ||
        !msi_columns(plan->files,
                     "File Component_ FileName FileSize Version Language Attributes Sequence", 0xc8,
                     1) ||
        plan->media->rows != 1 || msi_int(plan->media, 0, 0) != 1 ||
        msi_int(plan->media, 0, 1) != (int)plan->files->rows)
        return 50;
    unsigned seen = 0;
    for (unsigned i = 0; i < plan->files->rows; i++) {
        unsigned seq = msi_int(plan->files, i, 7), size = msi_int(plan->files, i, 3);
        if (!seq || seq > plan->files->rows || (seen & (1u << (seq - 1))) ||
            size > CabLimit - plan->bytes)
            return MsiInvalid;
        seen |= 1u << (seq - 1);
        plan->bytes += size;
    }
    return 0;
}
// Launch policy for a read-only package check. This is not an installer
// action and neither registers the product nor runs code from the medium.
static u32 msi_verify_cabinet(MsiData *db) {
    MsiPlan p = {.db = db};
    u32 err = msi_media_members(&p);
    if (err)
        return err;
    err = msi_cabinet_files(&p, 1);
    if (err)
        return err == 1603 ? MsiInvalid : err;
    unsigned written = 0;
    err = cab_extract(install_cabinet, msi_discard, &written);
    if (err == CabCheck || err == CabIo)
        return err;
    return err || written != p.bytes ? MsiInvalid : 0;
}
// Keep installer output private and separate from the media read buffer.
// The four-byte gaps between pages are zero in the anonymous worker arena.
typedef struct {
    unsigned offset, total;
} MsiProgress;
static u32 msi_archive_block(void *arg, unsigned offset, const u8 *data, unsigned n) {
    MsiProgress *state = arg;
    if (offset != state->offset || offset > state->total || n > state->total - offset)
        return 13;
    while (n) {
        unsigned used = state->offset % ArchivePage;
        unsigned count = n > ArchivePage - used ? ArchivePage - used : n;
        unsigned rows = submission ? SubmitPages : ArchiveBurst;
        unsigned row = state->offset / ArchivePage % rows;
        memcpy(install_page + row * ArchiveRow + used, data, count);
        state->offset += count;
        data += count;
        n -= count;
        used += count + row * ArchivePage;
        if (used == rows * ArchivePage || state->offset == state->total) {
            Message m = {
                .op = StageArchive, .a = package_request, .b = state->offset - used, .n = used};
            if (rpc(&m))
                return 29;
        }
    }
    return 0;
}
// A cabinet block can straddle several selected and unselected files.
// Advance an independent input cursor over all members, including skipped
// bytes. Only retained data advances the broker's compact output cursor.
typedef struct {
    MsiProgress output;
    MsiPlan *plan;
    unsigned read, member, mask;
} MsiSelection;
static u32 msi_selection_block(void *arg, unsigned offset, const u8 *data, unsigned n) {
    MsiSelection *s = arg;
    if (offset != s->read || offset > install_cabinet->unpacked ||
        n > install_cabinet->unpacked - offset)
        return 13;
    while (n) {
        if (s->member >= install_cabinet->count || s->member >= FileCount)
            return 13;
        const CabMember *member = install_cabinet->members + s->member;
        if (s->read < member->offset || s->read - member->offset > member->length)
            return 13;
        unsigned left = member->length - (s->read - member->offset);
        if (!left) {
            s->member++;
            continue;
        }
        unsigned take = n < left ? n : left;
        if (s->mask & (1u << s->member)) {
            if (s->plan && s->plan->copy_bytes) {
                MsiCopy *copy = &s->plan->copies[s->member];
                if (copy->size) {
                    if (!install_copies || copy->size != member->length ||
                        copy->captured != s->read - member->offset ||
                        copy->start > install_copy_capacity ||
                        copy->size > install_copy_capacity - copy->start ||
                        take > copy->size - copy->captured)
                        return MsiInvalid;
                    memcpy(install_copies + copy->start + copy->captured, data, take);
                    copy->captured += take;
                }
            }
            u32 status = msi_archive_block(&s->output, s->output.offset, data, take);
            if (status)
                return status;
        }
        s->read += take;
        data += take;
        n -= take;
    }
    return 0;
}
// Only after the cabinet has been consumed may the worker reuse its
// forward reader. The catalog has already validated the icon headers.
// Preserve all sector reservations and the broker's package read budget.
static u32 msi_write_icon(const MsiAttachment *file, MsiProgress *progress) {
    if (!msi_external || !file->stream || file->stream > MsiExternalStreams)
        return MsiInvalid;
    MsiExternalStream *stream = msi_external->streams + file->stream - 1;
    if (!stream->units || stream->err || stream->size != file->size)
        return MsiInvalid;
    if (file->size < 4096)
        return msi_archive_block(progress, progress->offset, stream->small, file->size);
    CfbSweep *s = install_sweep;
    if (!s ||
        !cf_sweep_begin(s, &msi_external->cf, &stream->chain, file->size, msi_package_fetch, 0))
        return MsiInvalid;
    while (s->end < file->size) {
        if (!cf_sweep_fill(s))
            return msi_media_error(&msi_external->cf);
        u32 error = msi_archive_block(progress, progress->offset, s->data, s->end - s->start);
        if (error)
            return error;
    }
    return 0;
}
static u32 msi_write_attachments(MsiPlan *p, MsiProgress *progress) {
    for (unsigned i = 0; i < p->additions; i++) {
        const MsiAttachment *f = p->extra + i;
        u32 error;
        if (f->copy) {
            if (!install_copies || f->copy > FileCount)
                return MsiInvalid;
            const MsiCopy *copy = &p->copies[f->copy - 1];
            if (copy->size != f->size || copy->captured != copy->size ||
                copy->start > install_copy_capacity ||
                copy->size > install_copy_capacity - copy->start)
                return MsiInvalid;
            error = msi_archive_block(progress, progress->offset, install_copies + copy->start,
                                      copy->size);
        } else if (f->stream)
            error = msi_write_icon(f, progress);
        else {
            if (f->start > p->content_bytes || f->size > p->content_bytes - f->start)
                return MsiInvalid;
            error = msi_archive_block(progress, progress->offset, p->content + f->start, f->size);
        }
        if (error)
            return error;
    }
    return 0;
}
// Report only the failed operation and its original status. Neither
// the contents of the cabinet nor guest-supplied names enter the log.
static unsigned msi_diag_uint(char *, unsigned, unsigned);
static u32 msi_archive_error(const char *stage, u32 reason, u32 result) {
    if (install_usage) {
        static const char label[] = "inchiki: MSI archive stage=";
        static const char status[] = " status=";
        char line[sizeof label + 24 + sizeof status + 12];
        unsigned n = sizeof label - 1;
        memcpy(line, label, n);
        for (unsigned i = 0; i < 24 && stage[i]; ++i)
            line[n++] = stage[i];
        memcpy(line + n, status, sizeof status - 1);
        n = msi_diag_uint(line, n + sizeof status - 1, reason);
        line[n++] = '\n';
        line[n] = 0;
        say(line);
    }
    return result;
}
static u32 msi_extract_payload(CabStore store, void *dest) {
    if (zip_peer && install_cabinet->compression == 1)
        return cab_grouped(install_cabinet, store, dest, zip_packets, zip_output, zip_submit);
    return cab_extract(install_cabinet, store, dest);
}
static u32 msi_write_archive(MsiPlan *plan, unsigned mask) {
    if (!install_page)
        return msi_archive_error("workspace", 8, 8);
    Message *m = &plan->batch;
    m->op = PrepareArchive;
    m->a = package_request;
    if (plan->bytes > archive_capacity || plan->added_bytes > archive_capacity - plan->bytes ||
        plan->cache_bytes > archive_capacity - plan->bytes - plan->added_bytes)
        return msi_archive_error("capacity", 112, 1603);
    unsigned payload = plan->bytes + plan->added_bytes, total = payload + plan->cache_bytes;
    m->value = total;
    u32 error = rpc(m);
    if (error)
        return msi_archive_error("prepare", error, 1603);
    MsiProgress progress = {.total = payload};
    if (mask || plan->copy_bytes) {
        // With no selection filter, visit every original member. Extra
        // files are written only after the whole cabinet has validated.
        MsiSelection choice = {.output = progress, .plan = plan, .mask = mask ? mask : ~0u};
        error = msi_extract_payload(msi_selection_block, &choice);
        if (error || choice.read != install_cabinet->unpacked || choice.output.offset != plan->bytes)
            return msi_archive_error("selection", error ? error : 13, 1603);
        progress = choice.output;
    } else {
        error = msi_extract_payload(msi_archive_block, &progress);
        if (error || progress.offset != plan->bytes)
            return msi_archive_error("extraction", error ? error : 13, 1603);
    }
    error = msi_write_attachments(plan, &progress);
    if (error || progress.offset != payload)
        return msi_archive_error("attachments", error ? error : 13, 1603);
    // The broker appends the exact locked source after files and links.
    // No worker bytes are accepted for the local installer database.
    while (progress.offset < total) {
        Message copy = {.op = CacheArchive, .a = package_request, .b = progress.offset};
        error = rpc(&copy);
        if (error)
            return msi_archive_error("cache", error, 1603);
        unsigned done = copy.b - progress.offset;
        if (copy.b <= progress.offset || copy.b > total ||
            (done != archive_cache_step(progress.offset, total) &&
             done != media_window(progress.offset, total)))
            return msi_archive_error("cache-progress", 13, 1603);
        progress.offset = copy.b;
    }
    if (plan->program) {
        Message launch = {.op = RunInstallProgram, .a = package_request, .b = plan->program};
        error = rpc(&launch);
        if (error)
            return msi_archive_error("program", error, 1603);
    }
    if (plan->scheduled.number) {
        error = msi_run_scheduled(plan);
        if (error)
            return msi_archive_error("deferred", error, error);
    }
    Message commit = {.op = CommitArchive, .a = package_request};
    error = rpc(&commit);
    return error ? msi_archive_error("commit", error, 1603) : 0;
}
static int msi_stage_member(MsiPlan *p, const Name *target, unsigned seq) {
    const CabMember *member = install_cabinet->members + seq - 1;
    Message *m = &p->batch;
    u8 *entry = m->data + m->n;
    if (!msi_stage(p, 0, target, 0))
        return 0;
    if (p->archive) {
        if (!member->length)
            return 0;
        encode(entry, 2, DeployArchive);
        encode(entry + 4, 4, member->length);
        return 1;
    }
    if (member->length > FileBytes - m->n)
        return 0;
    encode(entry, 2, DeployInline);
    encode(entry + 4, 4, member->length);
    memcpy(m->data + m->n, p->content + member->offset, member->length);
    m->n += member->length;
    return 1;
}
