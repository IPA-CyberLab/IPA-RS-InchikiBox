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
        unsigned row = state->offset / ArchivePage % ArchiveBurst;
        memcpy(install_page + row * ArchiveRow + used, data, count);
        state->offset += count;
        data += count;
        n -= count;
        used += count + row * ArchivePage;
        if (used == ArchiveChunk || state->offset == state->total) {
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
static u32 msi_write_attachments(MsiPlan *p, MsiProgress *progress) {
    u8 buffer[4096];
    for (unsigned i = 0; i < p->additions; i++) {
        const MsiAttachment *f = p->extra + i;
        if (!f->stream) {
            if (f->start > p->content_bytes || f->size > p->content_bytes - f->start ||
                msi_archive_block(progress, progress->offset, p->content + f->start, f->size))
                return 1603;
            continue;
        }
        for (unsigned pos = 0; pos < f->size;) {
            unsigned n = f->size - pos;
            if (n > sizeof buffer)
                n = sizeof buffer;
            if (msi_stream_piece(msi_external, f->stream - 1, pos, buffer, n) ||
                msi_archive_block(progress, progress->offset, buffer, n))
                return 1603;
            pos += n;
        }
    }
    return 0;
}
static u32 msi_write_archive(MsiPlan *plan, unsigned mask) {
    if (!install_page)
        return 8;
    Message *m = &plan->batch;
    m->op = PrepareArchive;
    m->a = package_request;
    if (plan->bytes > archive_capacity || plan->added_bytes > archive_capacity - plan->bytes ||
        plan->cache_bytes > archive_capacity - plan->bytes - plan->added_bytes)
        return 1603;
    unsigned payload = plan->bytes + plan->added_bytes, total = payload + plan->cache_bytes;
    m->value = total;
    if (rpc(m))
        return 1603;
    MsiProgress progress = {.total = payload};
    if (mask) {
        MsiSelection choice = {.output = progress, .mask = mask};
        if (cab_extract(install_cabinet, msi_selection_block, &choice) ||
            choice.read != install_cabinet->unpacked || choice.output.offset != plan->bytes)
            return 1603;
        progress = choice.output;
    } else if (cab_extract(install_cabinet, msi_archive_block, &progress) ||
               progress.offset != plan->bytes)
        return 1603;
    if (msi_write_attachments(plan, &progress) || progress.offset != payload)
        return 1603;
    // The broker appends the exact locked source after files and links.
    // No worker bytes are accepted for the local installer database.
    while (progress.offset < total) {
        Message copy = {.op = CacheArchive, .a = package_request, .b = progress.offset};
        if (rpc(&copy))
            return 1603;
        progress.offset += archive_cache_step(progress.offset, total);
    }
    if (plan->program) {
        Message launch = {.op = RunInstallProgram, .a = package_request, .b = plan->program};
        if (rpc(&launch))
            return 1603;
    }
    if (plan->scheduled.number) {
        u32 status = msi_run_scheduled(plan);
        if (status)
            return status;
    }
    Message commit = {.op = CommitArchive, .a = package_request};
    return rpc(&commit) ? 1603 : 0;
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
