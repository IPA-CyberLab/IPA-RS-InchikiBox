// Binary record fields have an independent byte cursor. A local source is
// a snapshot. A mounted stream is held by the worker's immutable catalog.
static u32 msi_attach_stream(MsiObject *o, unsigned field, unsigned source, unsigned size) {
    u32 status = msi_put(o, field, 0, 0, 0);
    if (status)
        return status;
    MsiCell *p = msi_cell(o->token, field);
    p->stream = source;
    p->size = size;
    p->integer = MsiNull;
    return 0;
}
static u32 msi_snapshot(MsiObject *o, unsigned field, const u8 *p, unsigned n) {
    if (n > MsiStreamBytes)
        return 50;
    MsiCell *old = msi_cell(o->token, field);
    unsigned slot = 0;
    while (slot < MsiLocalStreams && msi.in_use[slot] && (!old || old->stream != slot + 1))
        slot++;
    if (slot == MsiLocalStreams)
        return 8;
    u32 status = msi_attach_stream(o, field, slot + 1, n);
    if (status)
        return status;
    msi.in_use[slot] = 1;
    memcpy(msi.files[slot], p, n);
    return 0;
}
// The external UI receives a temporary record with its own token.
// An immutable media source can be shared, but neither the cursor nor
// a mutable local stream slot may be shared with the original record.
static MsiObject *msi_message_copy(const MsiObject *source) {
    MsiObject *copy = msi_create(MsiRecord, source->count);
    if (!copy)
        return 0;
    for (unsigned i = 0; i < MsiCells; ++i) {
        const MsiCell *p = msi.cells + i;
        if (p->record != source->token)
            continue;
        u32 status;
        if (!p->stream)
            status = msi_put(copy, p->field, p->integer, msi.pool + p->offset, p->length);
        else if (p->stream <= MsiLocalStreams)
            status = msi_snapshot(copy, p->field, msi.files[p->stream - 1], p->size);
        else
            status = msi_attach_stream(copy, p->field, p->stream, p->size);
        MsiCell *field = status ? 0 : msi_cell(copy->token, p->field);
        if (!field) {
            msi_release(copy);
            return 0;
        }
        field->size = p->size;
        field->position = p->position;
    }
    return copy;
}
