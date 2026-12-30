#include "msicatalog.h"
// A single virtual drive name. No path from the guest is ever passed to
// a host filesystem call. The broker only accepts bounded positional reads.
static int msi_media_name(u64 name, int wide) {
    static const char path[] = "D:\\PACKAGE.MSI";
    unsigned width = wide ? 2 : 1;
    if (!name)
        return 0;
    for (unsigned i = 0; i < sizeof(path); i++) {
        unsigned ch = load(name + i * width, width);
        if (cfb_upper(ch == '/' ? '\\' : ch) != (unsigned)path[i])
            return 0;
    }
    return 1;
}
static u32 msi_media_fetch(void *arg, u32 offset, u8 *out, u32 n) {
    (void)arg;
    Message m = {.op = ReadMedia, .a = offset, .n = n};
    if (n > sizeof(m.data) || rpc(&m) || m.n != n)
        return 0;
    memcpy(out, m.data, n);
    return m.b;
}
static int msi_catalog_info(CfbCursor *c, MsiData *db, CfbFetch fetch, void *arg) {
    u8 root[128];
    const MsiText label = MSI_LITERAL("\005SummaryInformation");
    unsigned n;
    return cf_open(c, fetch, arg, root) && decode(root + 80, 8) == 0xc1084 &&
           decode(root + 88, 8) == 0x46000000000000c0ull &&
           cf_read(c, label.s, label.n, db->file, sizeof(db->file), &n) &&
           msi_info_read(db, &db->summary, db->file, n);
}
static MsiCatalog *msi_external;
static u32 msi_verify_cabinet(MsiData *db);
// Reserve one reference for the read-only medium until worker teardown.
// All handles and views share checked bytes. Sessions retain private properties.
static u32 msi_media_acquire(unsigned *index, int schema) {
    if (!media_path)
        return 1619;
    MsiCatalog *s = msi_external;
    if (!s || !msi_books)
        return 8;
    CfbCursor *c = &s->cf;
    MsiData *db = msi_books + MsiBooks;
    if (!s->started) {
        s->started = 1;
        db->refs = 1;
        if (!msi_catalog_info(c, db, msi_media_fetch, 0))
            s->info = msi_media_error(c);
    }
    if (s->info)
        return s->info;
    if (schema || check_media) {
        if (s->started == 1) {
            s->started = 2;
            if (!msi_catalog_schema(s, db))
                s->schema = msi_media_error(c);
            else if (check_media)
                s->schema = msi_verify_cabinet(db);
        }
        if (s->schema)
            return s->schema;
    }
    db->refs++;
    *index = MsiBooks;
    return 0;
}
