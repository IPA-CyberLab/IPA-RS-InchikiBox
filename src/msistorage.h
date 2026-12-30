#include "cfb.h"
// A snapshot is shared by open views. It has no guest pointers or host file
// descriptors. Every table and string is checked before a handle is issued.
enum {
    MsiTables = 64,
    MsiColumns = 32,
    MsiRows = 512,
    MsiPropertyName = 72,
    MsiStrings = 4096,
    MsiUnits = 16384,
    MsiInvalid = 1620,
    MsiSyntax = 1615,
    MsiStringType = 0x800,
    MsiKey = 0x2000,
    MsiOptional = 0x1000
};
#include "msistreamname.h"
typedef struct {
    MsiText name;
    unsigned type, width, start;
} MsiColumn;
typedef struct {
    MsiText name;
    const u8 *data;
    unsigned rows, count, stride, keys;
    MsiColumn columns[MsiColumns];
} MsiTable;
typedef struct {
    unsigned type;
    u64 number;
    MsiText text;
} MsiInfoField;
typedef struct {
    unsigned count;
    MsiInfoField field[20];
} MsiInfo;
typedef struct {
    MsiInfo summary;
    Cfb book;
    union {
        u8 file[CfbBytes];
        u16 schema_storage[CfbBytes / 2];
    };
    u16 pool[MsiUnits];
    unsigned used, ids, count, refs, product_snapshot, pool_page;
    MsiText strings[MsiStrings];
    // The final two slots are read-only schema views. They never enter
    // the physical table count or the installation plan.
    MsiTable tables[MsiTables + 2];
} MsiData;
#define MSI_LITERAL(value) ((MsiText){u##value, sizeof(u##value) / 2 - 1})
// Windows keeps the original pool count for CP932 fields, including in
// wide getters. Decoded length must still bound all access to the text.
static unsigned msi_field_length(const MsiData *db, MsiText text) {
    if (db->pool_page != Japanese)
        return text.n;
    unsigned n = 0;
    for (unsigned i = 0; i < text.n; i++)
        n += decoded_sjis_width(text.s[i]);
    return n;
}
static int msi_same(MsiText a, MsiText b) {
    if (a.n != b.n)
        return 0;
    for (unsigned i = 0; i < a.n; i++)
        if (a.s[i] != b.s[i])
            return 0;
    return 1;
}
static int msi_name_char(u16 c, int first) {
    return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (!first && (c == '.' || (c >= '0' && c <= '9')));
}
static int msi_name(MsiText s) {
    if (!s.n || s.n > MsiPropertyName)
        return 0;
    for (unsigned i = 0; i < s.n; i++)
        if (!msi_name_char(s.s[i], !i))
            return 0;
    return 1;
}
static MsiTable *msi_table(MsiData *db, MsiText name) {
    for (unsigned i = 0; i < db->count; i++)
        if (msi_same(name, db->tables[i].name))
            return &db->tables[i];
    return 0;
}
static MsiTable *msi_query_table(MsiData *db, MsiText name) {
    for (unsigned i = MsiTables; i < MsiTables + 2; i++)
        if (db->tables[i].data && msi_same(db->tables[i].name, name))
            return db->tables + i;
    return msi_table(db, name);
}
static int msi_column(const MsiTable *t, MsiText name) {
    for (unsigned i = 0; i < t->count; i++)
        if (msi_same(name, t->columns[i].name))
            return (int)i;
    return -1;
}
static int msi_stored_name(const u8 *p, MsiText name) {
    static const char dictionary[] =
        "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._";
    unsigned size = decode(p + 64, 2) - 2, pos = 0;
    if (decode(p, 2) != 0x4840)
        return 0;
    for (unsigned i = 2; i < size; i += 2) {
        unsigned ch = decode(p + i, 2);
        if (ch >= 0x3800 && ch <= 0x47ff) {
            ch -= 0x3800;
            if (pos >= name.n || name.s[pos++] != (u16)dictionary[ch & 63])
                return 0;
            ch = dictionary[ch >> 6];
        } else if (ch >= 0x4800 && ch <= 0x483f)
            ch = dictionary[ch - 0x4800];
        if (pos >= name.n || name.s[pos++] != ch)
            return 0;
    }
    return pos == name.n;
}
static int msi_stream(const Cfb *c, MsiText name, const u8 **data, unsigned *bytes) {
    *data = 0;
    *bytes = 0;
    for (unsigned i = 0; i < c->count; i++) {
        const CfbStream *s = c->stream + i;
        if (!msi_stored_name(s->name, name))
            continue;
        if (*data)
            return 0;
        *data = c->data + s->offset;
        *bytes = s->size;
    }
    return 1;
}
// Keep earlier strings immovable, including across a failed decode.
// -1 distinguishes a full bank from a malformed reference or encoding.
static int msi_decode_bank(u16 *pool, unsigned *count, const u8 *bytes, unsigned n, unsigned page,
                           MsiText *out) {
    unsigned start = *count, at = start;
    if (at > MsiUnits)
        return 0;
    while (n) {
        unsigned used = 1;
        u32 ch = *bytes;
        if (page == Japanese)
            ch = decode_sjis(bytes, n, &used);
        else if (page == UTF8)
            ch = decode_utf8(bytes, n, &used);
        else if (ch > 127 && (page != 1252 || ch < 0xa0))
            return 0; // The printable Latin-1 range in Windows-1252 is identical.
        if (!ch || ch > 0x10ffff || (ch >= 0xd800 && ch <= 0xdfff) || !used || used > n)
            return 0;
        if (at + 1 + (ch >= 65536) > MsiUnits)
            return -1;
        if (ch >= 65536) {
            ch -= 65536;
            pool[at++] = 0xd800 + (ch >> 10);
            ch = 0xdc00 + (ch & 1023);
        }
        pool[at++] = ch;
        bytes += used;
        n -= used;
    }
    if (at - start > MsiStringMax)
        return 0;
    *out = (MsiText){pool + start, at - start};
    *count = at;
    return 1;
}
static int msi_decode_string(MsiData *db, const u8 *bytes, unsigned n, unsigned page,
                             MsiText *out) {
    return msi_decode_bank(db->pool, &db->used, bytes, n, page, out) == 1;
}
// Local databases retain their complete file. For external media the
// raw workspace retains only the two validated schema streams. Never
// allocate a spill string before both streams are in their final place.
static int msi_catalog_string(MsiData *db, unsigned *tail, const u8 *p, unsigned len,
                              unsigned page, MsiText *out) {
    _Static_assert(MsiUnits * 2 == CfbBytes, "catalog bank");
    int result = msi_decode_bank(db->pool, &db->used, p, len, page, out);
    if (result < 0 && *tail)
        result = msi_decode_bank(db->schema_storage, tail, p, len, page, out);
    return result;
}
static int msi_strings(MsiData *db) {
    const u8 *pool, *data;
    unsigned pn, dn, offset = 0;
    if (!msi_stream(&db->book, MSI_LITERAL("_StringPool"), &pool, &pn) ||
        !msi_stream(&db->book, MSI_LITERAL("_StringData"), &data, &dn) || !data || !pool ||
        pn < 4 || pn % 4 || pn / 4 > MsiStrings)
        return 0;
    u32 page = decode(pool, 4);
    if (page != 0 && page != 1252 && page != Japanese && page != UTF8)
        return 0;
    db->pool_page = page;
    db->ids = pn / 4;
    for (unsigned i = 1; i < db->ids; i++) {
        unsigned size = decode(pool + 4 * i, 2), refs = decode(pool + 4 * i + 2, 2);
        if (!size && !refs)
            continue;
        if (!size || !refs || size > dn - offset ||
            !msi_decode_string(db, data + offset, size, page, db->strings + i))
            return 0;
        // IDs are used for equality in primary keys and WHERE. Reject ambiguous encodings.
        for (unsigned j = 1; j < i; j++)
            if (msi_same(db->strings[i], db->strings[j]))
                return 0;
        offset += size;
    }
    return offset == dn;
}
static MsiText msi_id(MsiData *db, const u8 *p) {
    unsigned ref = decode(p, 2);
    return ref < db->ids ? db->strings[ref] : (MsiText){0};
}
static unsigned msi_width(unsigned type) {
    if (type & 0xc000)
        return 0;
    type &= ~(MsiKey | MsiOptional);
    if (type == 0x0104)
        return 4;
    if (type == 0x0502 || (type & 0xfd00) == 0x0d00)
        return 2;
    return 0;
}
static int msi_object_type(unsigned type) {
    return (type & ~MsiOptional) == 0x0900;
}
static int msi_definitions(MsiData *db, const u8 *tables, unsigned n, const u8 *cols, unsigned cn,
                           int objects) {
    if (db->count || !tables || !cols || !n || n % 2 || n / 2 > MsiTables || cn % 8 ||
        cn / 8 > MsiColumns * (n / 2))
        return 0;
    for (unsigned i = 0; i < n; i += 2) {
        MsiText name = msi_id(db, tables + i);
        if (!name.n || name.n > 31 || msi_table(db, name) ||
            msi_same(name, MSI_LITERAL("_Tables")) || msi_same(name, MSI_LITERAL("_Columns")))
            return 0;
        db->tables[db->count++].name = name;
    }
    unsigned rows = cn / 8;
    for (unsigned i = 0; i < rows; i++) {
        const u8 *p = cols + i * 2;
        MsiTable *t = msi_table(db, msi_id(db, p));
        unsigned number = decode(p + 2 * rows, 2) ^ 0x8000;
        MsiText name = msi_id(db, p + 4 * rows);
        unsigned type = decode(p + 6 * rows, 2) ^ 0x8000, width = msi_width(type);
        if (objects && msi_object_type(type))
            width = 2; // An object marker, never a string ID.
        if (!t || !name.n || name.n > 64 || !width || !number || number > MsiColumns ||
            t->columns[number - 1].width)
            return 0;
        t->columns[number - 1] = (MsiColumn){name, type, width, 0};
        t->count++;
    }
    for (unsigned i = 0; i < db->count; i++) {
        MsiTable *t = db->tables + i;
        // Upgrade.VersionMin and VersionMax are nullable parts of a
        // composite key. Require a non-nullable part and compare the tuple.
        unsigned required = 0;
        for (unsigned k = 0; k < t->count; k++) {
            MsiColumn *col = t->columns + k;
            if (!col->width || msi_column(t, col->name) != (int)k)
                return 0;
            t->stride += col->width;
            t->keys += !!(col->type & MsiKey);
            required += (col->type & (MsiKey | MsiOptional)) == MsiKey;
        }
        if (!required)
            return 0;
    }
    // Both streams have just passed bounds, identifier, uniqueness,
    // type and ordinal checks. For local databases they live in the
    // immutable CFB snapshot. For external media they stay in db->file
    // while individual user tables are loaded into db->book.data.
    db->tables[MsiTables] = (MsiTable){
        .name = MSI_LITERAL("_Tables"), .data = tables, .rows = n / 2, .count = 1,
        .stride = 2, .keys = 1, .columns = {{MSI_LITERAL("Name"), 0x2d40, 2, 0}}};
    db->tables[MsiTables + 1] = (MsiTable){
        .name = MSI_LITERAL("_Columns"), .data = cols, .rows = rows, .count = 4,
        .stride = 8, .keys = 2,
        .columns = {{MSI_LITERAL("Table"), 0x2d40, 2, 0},
                    {MSI_LITERAL("Number"), 0x2502, 2, 2 * rows},
                    {MSI_LITERAL("Name"), 0x0d40, 2, 4 * rows},
                    {MSI_LITERAL("Type"), 0x0502, 2, 6 * rows}}};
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
// Only these two known schemas may contain object markers. An immutable
// product snapshot can validate their rows without exposing their streams.
static u32 msi_storage_layout(const MsiTable *t) {
    int binary = msi_stream_table(t);
    if (binary && !msi_binary_layout(t))
        return MsiInvalid;
    for (unsigned k = 0; k < t->count; k++)
        if (!binary && msi_object_type(t->columns[k].type))
            return 50;
    return 0;
}
static int msi_schema(MsiData *db) {
    const u8 *tables, *cols;
    unsigned n, cn;
    return msi_stream(&db->book, MSI_LITERAL("_Tables"), &tables, &n) &&
           msi_stream(&db->book, MSI_LITERAL("_Columns"), &cols, &cn) &&
           msi_definitions(db, tables, n, cols, cn, db->product_snapshot);
}
static u32 msi_raw(const MsiTable *t, unsigned row, unsigned column) {
    const MsiColumn *col = &t->columns[column];
    return decode(t->data + col->start + row * col->width, col->width);
}
static u32 msi_number(u32 raw, unsigned width) {
    if (!raw)
        return MsiNull;
    return width == 4 ? raw ^ 0x80000000u : raw - 0x8000u;
}
static int msi_distinct(MsiTable *t, unsigned a, unsigned b) {
    for (unsigned k = 0; k < t->count; k++) {
        unsigned type = t->columns[k].type;
        if (!(type & MsiKey))
            continue;
        u32 x = msi_raw(t, a, k), y = msi_raw(t, b, k);
        if (x != y)
            return 1;
    }
    return 0;
}
static int msi_row_layout(MsiTable *t, unsigned size) {
    if (!t->stride || size % t->stride || size / t->stride > MsiRows)
        return 0;
    t->rows = size / t->stride;
    unsigned start = 0;
    for (unsigned k = 0; k < t->count; k++) {
        MsiColumn *col = &t->columns[k];
        col->start = start;
        start += t->rows * col->width;
    }
    return start == size;
}
static int msi_valid_rows(MsiData *db, MsiTable *t) {
    for (unsigned k = 0; k < t->count; k++) {
        const MsiColumn *col = t->columns + k;
        for (unsigned r = 0; r < t->rows; r++) {
            unsigned v = msi_raw(t, r, k);
            if (!v && !(col->type & MsiOptional))
                return 0;
            if (msi_object_type(col->type)) {
                if (v != 1)
                    return 0;
                continue;
            }
            if ((col->type & MsiStringType) && v) {
                unsigned limit = col->type & 255;
                if (v >= db->ids || !db->strings[v].n || (limit && db->strings[v].n > limit))
                    return 0;
            }
        }
    }
    if (msi_stream_table(t)) {
        for (unsigned i = 0; i < t->rows; i++) {
            MsiText name = db->strings[msi_raw(t, i, 0)];
            if (!msi_name(name))
                return 0;
            for (unsigned j = 0; j < i; j++)
                if (msi_same(name, db->strings[msi_raw(t, j, 0)]))
                    return 0;
        }
    }
    for (unsigned r = 0; r < t->rows; r++)
        for (unsigned prior = 0; prior < r; prior++)
            if (!msi_distinct(t, r, prior))
                return 0;
    return 1;
}
static int msi_check_table(MsiData *db, MsiTable *t) {
    unsigned size;
    return !msi_storage_layout(t) && msi_stream(&db->book, t->name, &t->data, &size) &&
           msi_row_layout(t, size) && msi_valid_rows(db, t);
}
static int msi_parse_tables(MsiData *db) {
    const u8 *root = cfb_directory(&db->book, 0);
    if (decode(root + 80, 8) != 0xc1084 || decode(root + 88, 8) != 0x46000000000000c0ull ||
        !msi_strings(db) || !msi_schema(db))
        return 0;
    for (unsigned i = 0; i < db->count; i++)
        if (!msi_check_table(db, db->tables + i))
            return 0;
    return 1;
}
static u32 msi_parse_status(MsiData *db, unsigned size) {
    if (!cfb_read(&db->book, db->file, size))
        return 1619;
    return msi_parse_tables(db) ? 0 : MsiInvalid;
}
