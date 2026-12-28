// MS-OLEPS, FMTID_SummaryInformation. Do not expose pointers to the
// serialized data or accept overlapping typed values.
static int msi_info_type(unsigned id) {
    if (id == 1)
        return 2; // VT_I2
    if ((id >= 2 && id <= 9) || id == 18)
        return 30; // VT_LPSTR
    if (id >= 11 && id <= 13)
        return 64; // VT_FILETIME
    if ((id >= 14 && id <= 16) || id == 19)
        return 3; // VT_I4
    return 0;
}
static const CfbStream *msi_summary_stream(const Cfb *c) {
    const MsiText label = MSI_LITERAL("\005SummaryInformation");
    for (unsigned i = 0; i < c->count; i++) {
        const CfbStream *s = c->stream + i;
        if (decode(s->name + 64, 2) != label.n * 2 + 2)
            continue;
        unsigned j = 0;
        while (j < label.n && decode(s->name + j * 2, 2) == label.s[j])
            j++;
        if (j == label.n)
            return s;
    }
    return 0;
}
static int msi_info_read(MsiData *db, MsiInfo *info, const u8 *p, unsigned size) {
    if (size < 56 || decode(p, 2) != 0xfffe || decode(p + 2, 2) > 1 || !cfb_zeros(p + 8, 16) ||
        decode(p + 24, 4) != 1 || decode(p + 28, 8) != 0x10684ff9f29f85e0ull ||
        decode(p + 36, 8) != 0xd9b3272b000891abull)
        return 0;
    unsigned pos = decode(p + 44, 4);
    if (pos < 48 || pos % 4 || pos > size - 8)
        return 0;
    p += pos;
    unsigned bytes = decode(p, 4), n = decode(p + 4, 4);
    if (!n || n >= 20 || bytes > size - pos || bytes % 4 || bytes < 8 + 8 * n)
        return 0;
    unsigned offsets[20] = {0}, page = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned id = decode(p + 8 + 8 * i, 4), offset = decode(p + 12 + 8 * i, 4);
        if (id >= 20 || offsets[id] || !msi_info_type(id) || offset % 4 || offset < 8 + 8 * n ||
            offset > bytes - 8)
            return 0;
        offsets[id] = offset;
        if (id == 1)
            page = decode(p + offset + 4, 2);
    }
    if (!offsets[1] || (page != 0 && page != 1252 && page != Japanese && page != UTF8))
        return 0;
    for (unsigned id = 1; id < 20; id++) {
        unsigned offset = offsets[id];
        if (!offset)
            continue;
        unsigned end = bytes;
        for (unsigned j = 1; j < 20; j++) {
            if (id != j && offsets[j] == offset)
                return 0;
            if (offsets[j] > offset && offsets[j] < end)
                end = offsets[j];
        }
        unsigned type = msi_info_type(id);
        const u8 *value = p + offset;
        if (end - offset < 8 || decode(value, 4) != type)
            return 0;
        MsiInfoField *f = info->field + id;
        f->type = type;
        if (type == 30) {
            unsigned len = decode(value + 4, 4);
            if (!len || len > end - offset - 8 || value[7 + len] ||
                !msi_decode_string(db, value + 8, len - 1, page, &f->text))
                return 0;
        } else {
            unsigned width = type == 64 ? 8 : (type == 2 ? 2 : 4);
            if (width > end - offset - 4)
                return 0;
            f->number = decode(value + 4, width);
        }
    }
    info->count = n;
    return 1;
}
static int msi_summary(MsiData *db) {
    if (db->summary.count)
        return 1;
    const CfbStream *s = msi_summary_stream(&db->book);
    if (!s)
        return 0;
    unsigned used = db->used;
    MsiInfo staged = {0};
    if (!msi_info_read(db, &staged, db->book.data + s->offset, s->size)) {
        db->used = used;
        return 0;
    }
    db->summary = staged;
    return 1;
}
