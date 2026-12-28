#include "cabinet.h"
static Cabinet *install_cabinet;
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
static u32 msi_open_cabinet(MsiPlan *p) {
    Cabinet *cab = install_cabinet;
    if (!cab)
        return 8;
    if (p->bytes > FileBytes)
        return 50;
    MsiText key = msi_field(p, p->media, 0, 3);
    if (key.n < 2 || key.s[0] != '#')
        return 50;
    u16 encoded[31];
    unsigned n = msi_encoded((MsiText){key.s + 1, key.n - 1}, encoded, 0);
    if (!n)
        return MsiInvalid;
    u32 code;
    if (p->session->index == MsiBooks) {
        unsigned source = 0, size = 0;
        code = msi_stream_source(msi_external, encoded, n, &source, &size);
        if (code)
            return code;
        if (!source)
            return 1603;
        MsiExternalStream *stream = msi_external->streams + (source - MsiLocalStreams - 1);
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
    return cab_extract(cab, msi_block, p->content) ? 1603 : 0;
}
static int msi_stage_member(MsiPlan *p, const Name *target, unsigned seq) {
    const CabMember *member = install_cabinet->members + seq - 1;
    Message *m = &p->batch;
    u8 *entry = m->data + m->n;
    if (!msi_stage(p, 0, target, 0) || member->length > FileBytes - m->n)
        return 0;
    encode(entry, 2, DeployInline);
    encode(entry + 4, 4, member->length);
    memcpy(m->data + m->n, p->content + member->offset, member->length);
    m->n += member->length;
    return 1;
}
