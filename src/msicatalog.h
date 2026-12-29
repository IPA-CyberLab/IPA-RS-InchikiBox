#include "cfbcursor.h"
// An immutable external MSI has one catalog per worker. Do not read a
// cabinet or any binary payload to answer a table or property query.
// Four independent live streams. Retain checked mini-stream contents
// or sector chains after close so a later query can reuse the same entry.
enum { MsiOpenStreams = 4, MsiExternalStreams = 16 };
typedef struct {
    u16 name[31], binary;
    unsigned units, size, err;
    union {
        CfbChain chain;
        u8 small[4096];
    };
} MsiExternalStream;
typedef struct {
    CfbCursor cf;
    MsiExternalStream streams[MsiExternalStreams];
    CfbChain strings;
    u32 offsets[MsiStrings + 1];
    u32 bytes, page, tables[MsiTables];
    u32 started, info, schema, tail;
    u8 small[4096], temp[MsiStringMax * 4];
} MsiCatalog;
static u32 msi_media_error(const CfbCursor *c) {
    return c->io ? 1619 : c->limit ? 50 : MsiInvalid;
}
static int msi_table_bytes(MsiCatalog *s, MsiText name, u8 *data, unsigned cap, unsigned *n) {
    u16 buf[31];
    unsigned length = msi_encoded(name, buf, 1);
    s->cf.missing = 0;
    return length && cf_read(&s->cf, buf, length, data, cap, n);
}
static int msi_string_index(MsiCatalog *s, MsiData *db) {
    unsigned n;
    if (!msi_table_bytes(s, MSI_LITERAL("_StringPool"), db->file, sizeof(db->file), &n) || n < 4 ||
        n % 4 || n / 4 > MsiStrings)
        return 0;
    db->ids = n / 4;
    s->page = decode(db->file, 4);
    if (s->page && s->page != 1252 && s->page != Japanese && s->page != UTF8) {
        s->cf.limit = 1;
        return 0;
    }
    u16 buf[31];
    u8 entry[128];
    unsigned units = msi_encoded(MSI_LITERAL("_StringData"), buf, 1);
    if (!units || !cf_entry(&s->cf, buf, units, entry))
        return 0;
    u64 length = decode(entry + 120, 8);
    if (length > s->cf.size)
        return 0;
    unsigned offset = 0;
    for (unsigned i = 1; i < db->ids; i++) {
        unsigned bytes = decode(db->file + 4 * i, 2), refs = decode(db->file + 4 * i + 2, 2);
        if ((bytes == 0) != (refs == 0) || bytes > length - offset)
            return 0;
        s->offsets[i] = offset;
        offset += bytes;
    }
    if (offset != length)
        return 0;
    s->offsets[db->ids] = s->bytes = offset;
    if (offset < 4096)
        return cf_read(&s->cf, buf, units, s->small, sizeof(s->small), &n) && n == offset;
    unsigned sector = s->cf.sector;
    s->strings.next = decode(entry + 116, 4);
    s->strings.length = (offset + sector - 1) / sector;
    // Validate the complete chain before any string is published. Resolve
    // sector numbers only. The string bytes themselves remain on the medium.
    return cf_chain(&s->cf, &s->strings, offset - 1, entry, 1);
}
static int msi_reference_text(MsiCatalog *s, MsiData *db, unsigned id, const u8 *p,
                              unsigned len) {
    MsiText text;
    unsigned used = db->used, tail = s->tail;
    int decoded = msi_catalog_string(db, &s->tail, p, len, s->page, &text);
    if (decoded <= 0) {
        if (decoded < 0)
            s->cf.limit = 1;
        return 0;
    }
    for (unsigned i = 1; i < db->ids; i++)
        if (msi_same(db->strings[i], text)) {
            db->used = used;
            s->tail = tail;
            return 0;
        }
    db->strings[id] = text;
    return 1;
}
// Collect references to one string column in bounded windows. Storage
// order and duplicate detection still follow the original row order. Only
// the I/O for adjacent, requested strings is combined. Holes are not read.
static int msi_column_ranges(MsiCatalog *s, const u8 *need, unsigned first, unsigned end) {
    unsigned sector = s->cf.sector;
    if (sector != 512 && sector != 4096)
        return 0;
    unsigned base = s->offsets[first];
    for (unsigned i = first; i < end;) {
        if (!(need[i / 8] & (1u << (i % 8)))) {
            ++i;
            continue;
        }
        unsigned start = s->offsets[i];
        while (++i < end && (need[i / 8] & (1u << (i % 8)))) {
            // A sector boundary already incurs its own cf_chain call.
            if (s->offsets[i] % sector && !cf_charge(&s->cf, 0))
                return 0;
        }
        unsigned stop = s->offsets[i];
        if (start < base || start >= stop || stop - base > sizeof(s->temp))
            return 0;
        while (start < stop) {
            unsigned n = sector - start % sector;
            if (n > stop - start)
                n = stop - start;
            if (!cf_chain(&s->cf, &s->strings, start, s->temp + (start - base), n))
                return 0;
            start += n;
        }
    }
    return 1;
}
static int msi_load_column(MsiCatalog *s, MsiData *db, const u8 *column, unsigned rows,
                           int nullable) {
    if (db->ids > MsiStrings)
        return 0;
    unsigned pos = 0;
    while (pos < rows) {
        u8 need[(MsiStrings + 7) / 8] = {0};
        unsigned first = db->ids, end = 0, stop = pos;
        for (; stop < rows; ++stop) {
            unsigned id = decode(column + 2 * stop, 2);
            if (!id && nullable)
                continue;
            if (!id || id >= db->ids)
                return 0;
            if (db->strings[id].n)
                continue;
            unsigned begin = s->offsets[id], after = s->offsets[id + 1];
            if (after <= begin || after > s->bytes)
                return 0;
            if (after - begin > sizeof(s->temp)) {
                s->cf.limit = 1;
                return 0;
            }
            unsigned lo = id < first ? id : first;
            unsigned hi = id + 1 > end ? id + 1 : end;
            if (s->offsets[hi] - s->offsets[lo] > sizeof(s->temp))
                break;
            first = lo;
            end = hi;
            need[id / 8] |= 1u << (id % 8);
        }
        if (!end)
            return stop == rows;
        int regular = s->bytes >= sizeof(s->small);
        if (regular && !msi_column_ranges(s, need, first, end))
            return 0;
        const u8 *data = regular ? s->temp : s->small;
        unsigned base = regular ? s->offsets[first] : 0;
        for (; pos < stop; ++pos) {
            unsigned id = decode(column + 2 * pos, 2);
            if (!id || db->strings[id].n)
                continue;
            unsigned offset = s->offsets[id], len = s->offsets[id + 1] - offset;
            if (!msi_reference_text(s, db, id, data + (offset - base), len))
                return 0;
        }
    }
    return 1;
}
static int msi_catalog_schema(MsiCatalog *s, MsiData *db) {
    // Resolve only the table and column names before validating the schema.
    if (!msi_string_index(s, db))
        return 0;
    unsigned n, cn;
    u8 *names = db->file;
    if (!msi_table_bytes(s, MSI_LITERAL("_Tables"), names, sizeof(db->file), &n) || !n || n % 2 ||
        n / 2 > MsiTables)
        return 0;
    u8 *cols = names + n;
    if (!msi_table_bytes(s, MSI_LITERAL("_Columns"), cols, sizeof(db->file) - n, &cn) || cn % 8 ||
        cn / 8 > MsiColumns * (n / 2))
        return 0;
    unsigned rows = cn / 8;
    if (!msi_load_column(s, db, names, n / 2, 0) || !msi_load_column(s, db, cols, rows, 0) ||
        !msi_load_column(s, db, cols + 4 * rows, rows, 0) ||
        !msi_definitions(db, names, n, cols, cn, 1))
        return 0;
    s->tail = (n + cn) / 2;
    return 1;
}
static int msi_binary_layout(const MsiTable *t) {
    return t->count == 2 && t->keys == 1 && t->stride == 4 &&
           msi_same(t->columns[0].name, MSI_LITERAL("Name")) &&
           msi_same(t->columns[1].name, MSI_LITERAL("Data")) &&
           (t->columns[0].type & 0xff00) == 0x2d00 && (t->columns[0].type & 255) &&
           t->columns[1].type == 0x0900;
}
static int msi_stream_table(const MsiTable *t) {
    return msi_same(t->name, MSI_LITERAL("Binary")) || msi_same(t->name, MSI_LITERAL("Icon"));
}
static u32 msi_catalog_read(MsiCatalog *s, MsiData *db, MsiTable *t) {
    int binary = msi_stream_table(t);
    if (binary && !msi_binary_layout(t))
        return MsiInvalid;
    for (unsigned k = 0; k < t->count; k++)
        if (!binary && msi_object_type(t->columns[k].type))
            return 50;
    unsigned offset = db->book.bytes, n;
    u8 *p = db->book.data + offset;
    if (!msi_table_bytes(s, t->name, p, sizeof(db->book.data) - offset, &n)) {
        // Empty declared tables can have no corresponding stream.
        if (!s->cf.missing)
            return msi_media_error(&s->cf);
        n = 0;
    }
    MsiTable staged = *t;
    staged.data = p;
    if (!msi_row_layout(&staged, n))
        return MsiInvalid;
    for (unsigned k = 0; k < staged.count; k++) {
        if (!(staged.columns[k].type & MsiStringType) || msi_object_type(staged.columns[k].type))
            continue;
        if (staged.columns[k].width != 2 ||
            !msi_load_column(s, db, staged.data + staged.columns[k].start, staged.rows, 1))
            return msi_media_error(&s->cf);
    }
    if (!msi_valid_rows(db, &staged))
        return MsiInvalid;
    if (binary) {
        for (unsigned i = 0; i < staged.rows; i++) {
            MsiText name = db->strings[msi_raw(&staged, i, 0)];
            if (!msi_name(name))
                return MsiInvalid;
            for (unsigned j = 0; j < i; j++)
                if (msi_same(name, db->strings[msi_raw(&staged, j, 0)]))
                    return MsiInvalid;
        }
    }
    *t = staged;
    db->book.bytes += n;
    return 0;
}
static u32 msi_catalog_load(MsiCatalog *s, MsiData *db, MsiTable *t) {
    if (!t)
        return 1628;
    if (t->data)
        return 0;
    unsigned slot = t - db->tables;
    if (slot >= db->count || slot >= MsiTables)
        return MsiInvalid;
    if (!s->tables[slot])
        s->tables[slot] = msi_catalog_read(s, db, t);
    return s->tables[slot];
}
