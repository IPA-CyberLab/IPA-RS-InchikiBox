#include "../src/linux.h"
#include "../src/bytes.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/nls.h"
#include "../src/msirecord.h"
#include "../src/msifields.h"
#include "../src/msistorage.h"
#include "../src/msisummary.h"
#include "../src/msiselect.h"
#include "../src/msierror.h"
#include "../src/msimodify.h"
#define B u8
#define W u16
#define D u32
#include "msidb/fixture.h"
#undef B
#undef W
#undef D
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            quit(__LINE__);                                                                        \
        }                                                                                          \
    } while (0)
static u8 image[CfbBytes];
static Cfb c;
static unsigned make(unsigned sector) {
    memset(image, 0, sizeof(image));
    return database_image(image, sector);
}
static void invalid(unsigned pos, unsigned width, u32 value) {
    unsigned length = make(512);
    encode(image + pos, width, value);
    CHECK(!cfb_read(&c, image, length));
}
static MsiData db;
static unsigned fresh(unsigned sector) {
    memset(&db, 0, sizeof(db));
    return database_image(db.file, sector);
}
static void corrupt(unsigned pos, unsigned n, u32 value) {
    unsigned length = fresh(512);
    encode(db.file + pos, n, value);
    CHECK(msi_parse_status(&db, length) != 0);
}
static void binary_markers(void) {
    // An object column holds a presence marker, not a string ID. In
    // particular, "2" must not pass even though the ID is in range.
    u8 bytes[] = {1, 0, 1, 0};
    MsiTable t = {
        .name = MSI_LITERAL("Binary"),
        .stride = 4,
        .count = 2,
        .keys = 1,
        .data = bytes,
        .columns = {{MSI_LITERAL("Name"), 0x2d48, 2, 0}, {MSI_LITERAL("Data"), 0x0900, 2, 0}}};
    db.ids = 3;
    db.strings[1] = MSI_LITERAL("Key");
    db.strings[2] = MSI_LITERAL("Wrong");
    CHECK(msi_row_layout(&t, sizeof(bytes)) && msi_valid_rows(&db, &t));
    CHECK(!msi_storage_layout(&t));
    t.name = MSI_LITERAL("Icon");
    CHECK(!msi_storage_layout(&t));
    t.columns[1].type = 0x1900;
    CHECK(msi_storage_layout(&t) == MsiInvalid);
    t.columns[1].type = 0x0900;
    t.name = MSI_LITERAL("Property");
    CHECK(msi_storage_layout(&t) == 50);
    t.name = MSI_LITERAL("Binary");
    db.strings[1] = MSI_LITERAL("Bad name");
    CHECK(!msi_valid_rows(&db, &t));
    db.strings[1] = MSI_LITERAL("Key");
    u8 duplicates[] = {1, 0, 2, 0, 1, 0, 1, 0};
    t.data = duplicates;
    CHECK(msi_row_layout(&t, sizeof(duplicates)) && msi_valid_rows(&db, &t));
    db.strings[2] = MSI_LITERAL("Key");
    CHECK(!msi_valid_rows(&db, &t));
    t.data = bytes;
    CHECK(msi_row_layout(&t, sizeof(bytes)));
    bytes[2] = 2;
    CHECK(!msi_valid_rows(&db, &t));
    bytes[2] = 0;
    CHECK(!msi_valid_rows(&db, &t));
    memset(&db, 0, sizeof(db));
}
// Attach a private column-major validation table to the already
// verified Metric fixture. No validation row is supplied by the host.
static void constraint_checks(MsiSelect *v, u32 view, MsiObject *p) {
    unsigned saved = db.ids;
    CHECK(db.count < MsiTables && db.ids + 2 < MsiStrings);
    unsigned yes = db.ids++, no = db.ids++;
    db.strings[yes] = MSI_LITERAL("Y");
    db.strings[no] = MSI_LITERAL("N");
    u8 bytes[4 * 24] = {0};
    MsiTable *t = db.tables + db.count++;
    *t = (MsiTable){
        .name = MSI_LITERAL("_Validation"), .count = 10, .data = bytes, .stride = 24, .keys = 2};
    const MsiText fields[] = {MSI_LITERAL("Table"),     MSI_LITERAL("Column"),
                              MSI_LITERAL("Nullable"),  MSI_LITERAL("MinValue"),
                              MSI_LITERAL("MaxValue"),  MSI_LITERAL("KeyTable"),
                              MSI_LITERAL("KeyColumn"), MSI_LITERAL("Category"),
                              MSI_LITERAL("Set"),       MSI_LITERAL("Description")};
    for (unsigned i = 0; i < 10; i++) {
        unsigned type = i == 3 || i == 4 ? 4 : i == 6 ? 2 : MsiStringType | 72;
        t->columns[i] = (MsiColumn){.name = fields[i],
                                    .type = 0x100 | type |
                                            (i < 2    ? MsiKey
                                             : i >= 3 ? MsiOptional
                                                      : 0),
                                    .width = type == 4 ? 4 : 2};
    }
    CHECK(msi_row_layout(t, sizeof bytes));
    for (unsigned i = 0; i < 4; i++) {
        encode(bytes + i * 2, 2, 3); // Metric
        encode(bytes + 8 + i * 2, 2, 4 + i);
        encode(bytes + 16 + i * 2, 2, i == 1 || i == 3 ? yes : no);
    }
    encode(bytes + t->columns[3].start + 8, 4, 0x80000000u - 10);
    encode(bytes + t->columns[4].start + 8, 4, 0x80000000u + 20);
    CHECK(msi_valid_rows(&db, t));
    CHECK(view_modify(v, view, 8, p->token) == 13 && v->errors[2] == ViewOverflow);
    CHECK(!msi_put(p, 3, -11, 0, 0) && view_modify(v, view, 8, p->token) == 13 &&
          v->errors[2] == ViewUnderflow);
    CHECK(!msi_put(p, 3, -10, 0, 0) && !view_modify(v, view, 8, p->token));
    CHECK(view_modify(v, view, 9, p->token) == 13 && v->errors[0] == ViewDuplicate);
    encode(bytes + t->columns[7].start, 2, 3);
    CHECK(view_modify(v, view, 8, p->token) == 50 && !v->errors[0]);
    encode(bytes + t->columns[7].start, 2, 0);
    t->rows = 3;
    CHECK(view_modify(v, view, 8, p->token) == 50);
    *t = (MsiTable){0};
    db.count--;
    db.strings[yes] = db.strings[no] = (MsiText){0};
    db.ids = saved;
}
static void view_checks(void) {
    MsiSelect v;
    CHECK(sql_parse(&v, &db, MSI_LITERAL("SELECT * FROM Metric")) && !sql_execute(&v, 0));
    MsiObject *p = msi_create(MsiRecord, 4), *f = msi_create(MsiRecord, 1);
    CHECK(p && f);
    u32 view = 390;
    CHECK(!msi_put_text(p, 1, MSI_LITERAL("alpha")));
    CHECK(!msi_put_text(p, 0, MSI_LITERAL("keep")));
    CHECK(view_modify(&v, view, 0, p->token) == 1627); // never fetched
    CHECK(!view_modify(&v, view, -1, p->token) && v.cursor == 1);
    CHECK(msi_integer(msi_cell(p->token, 3)) == 123456);
    CHECK(!msi_put(p, 3, 11, 0, 0));
    CHECK(view_modify(&v, view + 1, 0, p->token) == 1627);
    CHECK(!view_modify(&v, view, 0, p->token) && msi_integer(msi_cell(p->token, 3)) == 123456);
    CHECK(msi_cell(p->token, 0)->length == 4);
    CHECK(view_modify(&v, view, 9, p->token) == 1627 && !v.cursor);
    CHECK(view_validate(&v, p, 9) == 13);
    save(STACK, 4, 2);
    CHECK(view_get_error(&v, STACK + 8, STACK, 1) == (u32)-2 && load(STACK, 4) == 4);
    save(STACK, 4, 5);
    CHECK(!view_get_error(&v, STACK + 8, STACK, 0) && !load(STACK, 4));
    save(STACK, 4, 5);
    CHECK(view_get_error(&v, STACK + 8, STACK, 1) == ViewDuplicate &&
          load(STACK + 8, 8) == 0x0065006d0061004eul && !load(STACK + 16, 2));
    CHECK(!view_get_error(&v, STACK + 8, STACK, 1) && !load(STACK, 4));
    // A short ANSI read reaches the same list terminator as a wide read.
    CHECK(view_validate(&v, p, 9) == 13);
    save(STACK, 4, 2);
    save(STACK + 8, 8, ~0ul);
    CHECK(view_get_error(&v, STACK + 8, STACK, 0) == (u32)-2 && load(STACK, 4) == 4 &&
          load(STACK + 8, 4) == 0xffff004eu);
    save(STACK, 4, 5);
    CHECK(!view_get_error(&v, STACK + 8, STACK, 0) && !load(STACK, 4));
    save(STACK, 4, 5);
    CHECK(view_get_error(&v, STACK + 8, STACK, 0) == ViewDuplicate && load(STACK, 4) == 4 &&
          load(STACK + 8, 8) == 0xffffff00656d614eul);
    CHECK(!view_get_error(&v, STACK + 8, STACK, 1) && !load(STACK, 4));
    save(STACK, 4, 5);
    CHECK(view_get_error(&v, STACK + 8, STACK, 1) == ViewDuplicate);
    CHECK(!msi_put(p, 2, 32768, 0, 0) && !msi_put(p, 3, MsiNull, 0, 0));
    CHECK(view_modify(&v, view, 8, p->token) == 1627);
    CHECK(!view_modify(&v, view, 0, p->token));
    constraint_checks(&v, view, p);
    CHECK(!msi_put(p, 2, 32768, 0, 0) && !msi_put(p, 3, MsiNull, 0, 0));
    CHECK(view_validate(&v, p, 8) == 13);
    save(STACK, 4, 32);
    CHECK(view_get_error(&v, STACK + 8, STACK, 1) == ViewOverflow && load(STACK + 8, 2) == 'D');
    save(STACK, 4, 32);
    CHECK(view_get_error(&v, STACK + 8, STACK, 1) == ViewRequired && load(STACK + 8, 2) == 'T');
    CHECK(!msi_put_text(p, 1, MSI_LITERAL("unknown")) &&
          view_modify(&v, view, -1, p->token) == 1627);
    CHECK(!v.cursor && !msi_cell(p->token, 1) && !msi_cell(p->token, 3));
    CHECK(view_modify(&v, view, 0, p->token) == 1627);
    CHECK(!msi_put_text(p, 0, MSI_LITERAL("keep")) && !msi_put_text(p, 1, MSI_LITERAL("alpha")));
    CHECK(!view_modify(&v, view, -1, p->token));
    CHECK(view_modify(&v, view, 1, p->token) == 50);
    // Saturate the string pool. Restoring the row requires additional
    // units. Keep the prior values, including field zero, on failure.
    CHECK(!msi_put_text(p, 1, MSI_LITERAL("a")) && !msi_put(p, 4, MsiNull, 0, 0));
    static u16 full[MsiChars];
    CHECK(!msi_put(f, 1, MsiNull, full, MsiChars - msi.used) && msi.used == MsiChars);
    CHECK(view_modify(&v, view, 0, p->token) == 8 && msi_cell(p->token, 1)->length == 1 &&
          msi_cell(p->token, 0)->length == 4 && msi.used == MsiChars);
    msi_release(f);
    CHECK(!view_modify(&v, view, 0, p->token));
    view_reset(&v, view);
    CHECK(view_modify(&v, view, 0, p->token) == 1627);
    CHECK(sql_parse(&v, &db, MSI_LITERAL("SELECT Total,Name FROM Metric WHERE Name='beta'")));
    CHECK(!sql_execute(&v, 0));
    MsiObject *q = msi_create(MsiRecord, 2);
    CHECK(q && !msi_put_text(q, 2, MSI_LITERAL("alpha")));
    CHECK(view_modify(&v, view, -1, q->token) == 1627);
    CHECK(!msi_put_text(q, 2, MSI_LITERAL("beta")) && !view_modify(&v, view, -1, q->token));
    CHECK((int)msi_integer(msi_cell(q->token, 1)) == -654321 && v.cursor == 2);
    CHECK(view_modify(&v, view, 9, q->token) == 1627 && !v.cursor);
    CHECK(view_validate(&v, q, 9) == 50);
    view_reset(&v, view);
    msi_release(p);
    msi_release(q);
    CHECK(!msi.used);
}
static void schema_views(void) {
    MsiSelect v;
    CHECK(!msi_table(&db, MSI_LITERAL("_Tables")) && db.count == 2);
    CHECK(sql_parse(&v, &db, MSI_LITERAL("SELECT Name FROM _Tables WHERE Name='Metric'")));
    CHECK(v.count == 1 && v.table->keys == 1 && v.table->rows == 2 && !sql_execute(&v, 0));
    CHECK(sql_matches(&v, 0) != sql_matches(&v, 1));
    CHECK(sql_parse(&v, &db, MSI_LITERAL("SELECT Number, Name, Type FROM _Columns WHERE Table=?")));
    CHECK(v.count == 3 && v.table->keys == 2 && v.table->rows == 6);
    MsiObject *arg = msi_create(MsiRecord, 1);
    CHECK(arg && !msi_put_text(arg, 1, MSI_LITERAL("Metric")) && !sql_execute(&v, arg));
    msi_release(arg);
    MsiTable *metric = msi_table(&db, MSI_LITERAL("Metric"));
    unsigned seen = 0;
    for (unsigned i = 0; i < v.table->rows; i++) {
        if (!sql_matches(&v, i))
            continue;
        u32 k = msi_number(msi_raw(v.table, i, 1), 2);
        CHECK(k && k <= metric->count && !(seen & (1u << k)));
        seen |= 1u << k;
        CHECK(msi_same(metric->columns[k - 1].name, db.strings[msi_raw(v.table, i, 2)]));
        CHECK(metric->columns[k - 1].type == msi_number(msi_raw(v.table, i, 3), 2));
    }
    CHECK(seen == 30);
    CHECK(!sql_parse(&v, &db, MSI_LITERAL("SELECT Number FROM _Tables")));
    CHECK(!sql_parse(&v, &db, MSI_LITERAL("SELECT * FROM _Columns WHERE Offset=0")));
    CHECK(!sql_parse(&v, &db, MSI_LITERAL("DELETE FROM _Tables")));
}
static void catalog(void) {
    binary_markers();
    for (unsigned sector = 512; sector <= 4096; sector *= 8) {
        unsigned length = fresh(sector);
        CHECK(!msi_parse_status(&db, length) && db.count == 2);
        MsiTable *metric = msi_table(&db, MSI_LITERAL("Metric"));
        schema_views();
        view_checks();
        CHECK(metric && metric->rows == 2 && metric->keys == 1 && metric->stride == 10);
        CHECK(!msi_table(&db, MSI_LITERAL("metric")));
        CHECK(msi_same(db.strings[msi_raw(metric, 0, 3)], MSI_LITERAL("日本")));
        MsiSelect v;
        CHECK(!sql_parse(&v, &db, MSI_LITERAL("SELECT * FROM Property WHERE Property='Mode")));
        CHECK(!sql_parse(&v, &db,
                         MSI_LITERAL("SELECT Value FROM Property WHERE Property='M' OR 1=1")));
        CHECK(!sql_parse(&v, &db, MSI_LITERAL("SELECT Delta FROM Metric WHERE Total=-2147483648")));
        CHECK(!sql_parse(&v, &db, MSI_LITERAL("SELECT delta FROM Metric")));
        CHECK(!sql_parse(&v, &db, MSI_LITERAL("SELECT * FROM Metric WHERE Delta='0'")));
        CHECK(sql_parse(&v, &db, MSI_LITERAL("SELECT Delta,Total FROM Metric WHERE Total=?")));
        CHECK(sql_execute(&v, 0) == 1627 && !v.active);
        MsiObject *p = msi_create(MsiRecord, 1);
        CHECK(p && !msi_put(p, 1, (u32)-654321, 0, 0));
        CHECK(!sql_execute(&v, p));
        msi_release(p);
        CHECK(!sql_matches(&v, 0) && sql_matches(&v, 1));
        CHECK(sql_parse(&v, &db, MSI_LITERAL("SELECT * FROM Metric WHERE Delta=0")));
        CHECK(!sql_execute(&v, 0) && !sql_matches(&v, 1)); // NULL != 0
    }
    corrupt(1024 + 80, 4, 0xc1082); // transform
    corrupt(2560, 4, 0x800003a4);   // unsupported long IDs
    corrupt(2560 + 4, 2, 0x7fff);
    corrupt(2560 + 64, 1, 0);  // NUL
    corrupt(2560 + 194, 2, 1); // repeated table
    corrupt(2560 + 256 + 12, 2, 0x8000);
    corrupt(2560 + 256 + 14, 2, 0x8001); // repeated column ordinal
    corrupt(2560 + 256 + 26, 2, 1);      // repeated column name
    corrupt(2560 + 256 + 36, 2, 0x8900); // object column
    corrupt(2560 + 256 + 36, 2, 0x8d48); // no primary key
    corrupt(2560 + 320, 2, 0);           // NULL primary key
    corrupt(2560 + 322, 2, 8);           // same primary key in both rows
    corrupt(2560 + 324, 2, 16);          // dangling string ID
    corrupt(2560 + 384 + 8, 4, 0);       // NULL i4
    corrupt(1024 + 128 + 120, 4, 19);    // partial row
}
static void info_set(void) {
    u8 raw[92] = {0};
    encode(raw, 2, 0xfffe);
    encode(raw + 24, 4, 1);
    encode(raw + 28, 8, 0x10684ff9f29f85e0ull);
    encode(raw + 36, 8, 0xd9b3272b000891abull);
    encode(raw + 44, 4, 48);
    u8 *p = raw + 48;
    encode(p, 4, 44);
    encode(p + 4, 4, 2);
    encode(p + 8, 4, 1);
    encode(p + 12, 4, 24);
    encode(p + 16, 4, 7);
    encode(p + 20, 4, 32);
    encode(p + 24, 4, 2);
    encode(p + 28, 4, 932);
    encode(p + 32, 4, 30);
    encode(p + 36, 4, 4);
    memcpy(p + 40, "x64", 4);
    MsiInfo data = {0};
    CHECK(msi_info_read(&db, &data, raw, sizeof(raw)) && data.count == 2);
    CHECK(msi_same(data.field[7].text, MSI_LITERAL("x64")));
    for (unsigned i = 0; i < sizeof(raw); i++)
        CHECK(!msi_info_read(&db, &data, raw, i));
    encode(p + 20, 4, 24);
    CHECK(!msi_info_read(&db, &data, raw, sizeof(raw))); // overlap
    encode(p + 20, 4, 32);
    encode(p + 36, 4, 0xffffffff);
    CHECK(!msi_info_read(&db, &data, raw, sizeof(raw))); // overflow
    encode(p + 36, 4, 4);
    p[43] = 1;
    CHECK(!msi_info_read(&db, &data, raw, sizeof(raw))); // missing terminator
    p[43] = 0;
    p[16] = 1;
    CHECK(!msi_info_read(&db, &data, raw, sizeof(raw))); // duplicate
    p[16] = 7;
    encode(raw + 44, 4, ~0u);
    CHECK(!msi_info_read(&db, &data, raw, sizeof(raw)));
}
#include "range.h"
#include "sweep.h"
static int one_reference(unsigned id) {
    u8 ref[2];
    encode(ref, 2, id);
    return msi_load_column(&remote, &db, ref, 1, 0);
}
static void catalog_storage(void) {
    extent = make(512);
    CHECK(open_remote() && remote.tail && remote.tail < 64);
    unsigned begin = remote.tail;
    u8 save[128];
    memcpy(save, db.file, begin * 2);
    db.used = MsiUnits;
    MsiTable *table = msi_table(&db, MSI_LITERAL("Metric"));
    CHECK(table && !msi_catalog_load(&remote, &db, table));
    CHECK(remote.tail > begin && db.used == MsiUnits);
    for (unsigned i = 0; i < begin * 2; i++)
        CHECK(save[i] == db.file[i]);

    memset(&db, 0, sizeof db);
    memset(&remote, 0, sizeof remote);
    db.ids = 4;
    db.used = MsiUnits - 1;
    remote.page = UTF8;
    const u8 emoji[] = {0xf0, 0x9f, 0x98, 0x80};
    memcpy(remote.small, emoji, 4);
    memcpy(remote.small + 4, emoji, 4);
    remote.small[8] = 'A';
    remote.offsets[2] = 4;
    remote.offsets[3] = 8;
    remote.bytes = remote.offsets[4] = 9;
    // Before schema validation the entire staging area is reserved.
    CHECK(!one_reference(1) && remote.cf.limit);
    CHECK(db.used == MsiUnits - 1 && !remote.tail && !db.strings[1].n);
    remote.cf.limit = 0;
    remote.tail = MsiUnits - 3;
    CHECK(one_reference(1) && db.strings[1].n == 2);
    CHECK(db.strings[1].s[0] == 0xd83d && db.strings[1].s[1] == 0xde00);
    CHECK(db.used == MsiUnits - 1 && remote.tail == MsiUnits - 1);
    CHECK(!one_reference(2) && remote.cf.limit);
    CHECK(!db.strings[2].n && remote.tail == MsiUnits - 1);
    CHECK(one_reference(3) && db.used == MsiUnits);
    remote.cf.limit = 0;
    remote.tail = begin;
    CHECK(!one_reference(2) && !remote.cf.limit); // duplicate
    CHECK(remote.tail == begin && db.used == MsiUnits && !db.strings[2].n);
    remote.small[7] = 'X';
    CHECK(!one_reference(2) && !remote.cf.limit);
    CHECK(remote.tail == begin && db.used == MsiUnits && !db.strings[2].n);
}
static void error_scopes(void) {
    CHECK(!msi_last_record());
    CHECK(msi_missing(1607, 2709, MSI_LITERAL("Parent")) == 1607);
    msi_borrow(17);
    CHECK(!msi_last_record());
    CHECK(msi_missing(1606, 2711, MSI_LITERAL("Child")) == 1606);
    msi_error_begin(ApiMsiGetPropertyA);
    MsiObject *o = msi_lookup(msi_last_record());
    CHECK(o && !msi_last_record() && msi_integer(msi_cell(o->token, 1)) == 2711);
    msi_release(o);
    CHECK(msi_missing(267, 2727, MSI_LITERAL("ChildDir")) == 267);
    msi_borrow(0);
    msi_borrow(18);
    CHECK(!msi_last_record());
    msi_error_begin(ApiMsiViewModify);
    msi_borrow(0);
    o = msi_lookup(msi_last_record());
    CHECK(o && msi_integer(msi_cell(o->token, 1)) == 2709);
    MsiCell *cell = msi_cell(o->token, 2);
    CHECK(cell &&
          msi_same((MsiText){msi.pool + cell->offset, cell->length}, MSI_LITERAL("Parent")));
    msi_release(o);
    CHECK(msi_missing(267, 2727, MSI_LITERAL("Old")) == 267);
    msi_error_begin(ApiMsiGetSummaryInformationA);
    CHECK(!msi_last_record());
}
static void localized_record(void) {
    // A half-width katakana occupies one byte. Only the middle four
    // UTF-16 units belong to the field. The next two are independent.
    static const u16 neighbors[] = {0x1234, 'A', 0xff76, 0x30e2, 0x8a9e, 0x5678, 0x7654};
    MsiText value = {neighbors + 1, 4};
    db.pool_page = UTF8;
    CHECK(msi_field_length(&db, value) == 4);
    db.pool_page = Japanese;
    unsigned count = msi_field_length(&db, value);
    CHECK(count == 6);
    unsigned saved = thread_memory;
    thread_memory |= 1;
    for (unsigned capacity = 0; capacity <= 8; capacity++) {
        u64 dst = STACK + StackSize - 2 * capacity;
        memset(stack + StackSize - 20, 0xaa, 20);
        save(STACK, 4, capacity);
        CHECK(msi_copy_field(value.s, value.n, count, 1, dst, STACK) ==
              (capacity <= count ? 234u : 0u));
        CHECK(load(STACK, 4) == count && load(dst - 2, 2) == 0xaaaa);
        for (unsigned k = 0; k < capacity; k++) {
            unsigned expected = k > count                         ? 0xaaaa
                                : k < value.n && k + 1 < capacity ? value.s[k]
                                                                  : 0;
            CHECK(load(dst + 2 * k, 2) == expected);
        }
    }
    // The reported pool size cannot become an upper bound on the
    // source read, even when a count-only call precedes the real copy.
    save(STACK, 4, 0);
    CHECK(!msi_copy_field(value.s, value.n, count, 1, 0, STACK) && load(STACK, 4) == 6);
    thread_memory = saved;
}
static void callback_fields(void) {
    MsiObject *source = msi_create(MsiRecord, 65535);
    CHECK(source && !msi_put(source, 0, MsiNull, u"項目[1]", 5));
    CHECK(!msi_put(source, 1, 42, 0, 0));
    CHECK(!msi_put(source, 65535, MsiNull, u"末尾", 2));
    msi_cell(source->token, 65535)->size = 4;
    const u8 bytes[] = {9, 4, 7};
    CHECK(!msi_snapshot(source, 4, bytes, 3));
    MsiCell *original = msi_cell(source->token, 4);
    original->position = 1;
    CHECK(!msi_attach_stream(source, 5, MsiLocalStreams + 1, 512));
    MsiCell *media = msi_cell(source->token, 5);
    media->position = 32;
    u32 stale = 0;
    for (unsigned i = 0; i < 2 * MsiHandles; i++) {
        MsiObject *temp = msi_message_copy(source);
        CHECK(temp && temp != source && temp->count == 65535 && temp->token != stale);
        CHECK(!msi_cell(temp->token, 2) && msi_integer(msi_cell(temp->token, 1)) == 42);
        MsiCell *last = msi_cell(temp->token, 65535);
        CHECK(last && last->length == 2 && last->size == 4 && msi.pool[last->offset] == u'末');
        MsiCell *local = msi_cell(temp->token, 4);
        CHECK(local && local->stream != original->stream && local->position == 1 &&
              local->size == 3);
        CHECK(msi.files[local->stream - 1][1] == 4);
        msi.files[local->stream - 1][1] = 0;
        local->position++;
        MsiCell *shared = msi_cell(temp->token, 5);
        CHECK(shared && shared->stream == media->stream && shared->position == 32);
        shared->position = 511;
        CHECK(!msi_put(temp, 1, 77, 0, 0) && !msi_put(temp, 0, MsiNull, u"x", 1));
        stale = temp->token;
        msi_release(temp);
        CHECK(!msi_lookup(stale) && msi.used == 7 && msi_integer(msi_cell(source->token, 1)) == 42);
        CHECK(msi.files[original->stream - 1][1] == 4 && original->position == 1 &&
              media->position == 32);
    }
    // No available local slot. Drop the partially copied text and object.
    MsiObject *holder = msi_create(MsiRecord, MsiLocalStreams);
    CHECK(holder);
    for (unsigned i = 1; i < MsiLocalStreams; i++)
        CHECK(!msi_snapshot(holder, i, bytes, 3));
    CHECK(!msi_message_copy(source) && msi.used == 7);
    msi_release(holder);
    // Force partial failure in each bounded arena, then repeat successfully.
    holder = msi_create(MsiRecord, MsiCells);
    CHECK(holder);
    for (unsigned i = 0; i < MsiCells - 7; i++)
        CHECK(!msi_put(holder, i, 17, 0, 0));
    CHECK(!msi_message_copy(source) && msi.used == 7);
    msi_clear(holder);
    for (unsigned i = 0; i < 8; i++)
        CHECK(!msi_put(holder, i, MsiNull, msi.scratch, MsiStringMax - (i == 7 ? 13 : 0)));
    CHECK(!msi_message_copy(source) && msi.used == MsiChars - 6);
    msi_release(holder);
    MsiObject *outside[MsiHandles - 1];
    for (unsigned i = 0; i < MsiHandles - 1; i++) {
        outside[i] = msi_create(MsiRecord, 0);
        CHECK(outside[i]);
    }
    CHECK(!msi_message_copy(source) && msi.used == 7);
    for (unsigned i = 0; i < MsiHandles - 1; i++)
        msi_release(outside[i]);
    MsiObject *copy = msi_message_copy(source);
    CHECK(copy);
    msi_release(copy);
    msi_release(source);
    CHECK(!msi.used);
    for (unsigned i = 0; i < MsiLocalStreams; i++)
        CHECK(!msi.in_use[i]);
}
void boot(void) {
    callback_fields();
    error_scopes();
    localized_record();
    catalog();
    info_set();
    mini_cases(512);
    mini_cases(4096);
    linked_words(512);
    linked_words(4096);
    fat_words(512);
    fat_words(4096);
    mini_run(512);
    mini_run(4096);
    sparse_media();
    skewed_tree();
    western_strings();
    composite_keys();
    remote_table();
    catalog_storage();
    string_windows();
    for (unsigned sector = 512; sector <= 4096; sector *= 8) {
        sweep_test(sector);
        unsigned length = make(sector);
        CHECK(cfb_read(&c, image, length));
        extent = length;
        CHECK(verify_range(image));
        CHECK(c.count == 6 && c.rootSize == 448 && c.stream[0].size == 4);
        CHECK(decode(c.data + c.stream[0].offset, 4) == 0x00030001);
        for (unsigned at = 0; at < length; at += 512)
            CHECK(!cfb_read(&c, image, at));
    }
    invalid(0, 1, 0);
    invalid(26, 2, 4);
    invalid(28, 2, 0xfeff);
    invalid(40, 4, 1);
    invalid(44, 4, 2);
    invalid(48, 4, CfbEnd);
    invalid(56, 4, 1024);
    invalid(60, 4, 0);
    invalid(64, 4, ~0u);
    invalid(68, 4, 4);
    invalid(76, 4, 5);
    invalid(80, 4, 3);
    invalid(512, 4, CfbEnd);
    invalid(516, 4, 1); // cycle
    invalid(520, 4, 3); // shared sector
    invalid(528, 4, 4);
    invalid(1024 + 76, 4, 8);
    invalid(1024 + 120, 4, 447);
    invalid(1024 + 124, 4, 1);
    invalid(1152 + 64, 2, 66);
    invalid(1152 + 68, 4, 2);
    invalid(1152 + 72, 4, 0);
    invalid(1152 + 76, 4, 4);
    invalid(1152 + 116, 4, 5); // reused mini sector
    invalid(1152 + 120, 4, ~0u);
    invalid(1280 + 67, 1, 0);       // adjacent red
    invalid(1280 + 68, 4, CfbFree); // orphan
    invalid(1280 + 72, 4, 5);
    invalid(2048 + 4, 4, 1);
    invalid(2048 + 4, 4, 7);
    invalid(2048 + 4, 4, CfbEnd);
    // One 4096-byte stream in eight regular sectors, in reverse order.
    unsigned n = make(512);
    u8 *entry = image + 1024 + 7 * 128;
    const u16 name[] = u"Z";
    directory(entry, name, CfbFree, CfbFree, 12, 4096);
    image[1152 + 67] = 1;
    dword(image + 1152 + 68, 7);
    for (unsigned i = 5; i <= 12; i++) {
        dword(image + 512 + i * 4, i == 5 ? CfbEnd : i - 1);
        image[512 * (i + 1)] = i;
    }
    CHECK(cfb_read(&c, image, n + 4096) && c.count == 7);
    extent = n + 4096;
    CHECK(verify_range(image));
    CHECK(c.stream[3].size == 4096);
    for (unsigned i = 0; i < 8; i++)
        CHECK(c.data[c.stream[3].offset + 512 * i] == 12 - i);
    dword(image + 512 + 5 * 4, 12);
    CHECK(!verify_range(image));
    CHECK(!cfb_read(&c, image, n + 4096));
    quit(0);
}
