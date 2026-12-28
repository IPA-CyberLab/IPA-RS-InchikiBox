#include "cfbcursor.h"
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
static int msi_media_root(CfbCursor *cursor) {
    u8 root[128];
    return cf_open(cursor, msi_media_fetch, 0, root) && decode(root + 80, 8) == 0xc1084 &&
           decode(root + 88, 8) == 0x46000000000000c0ull;
}
static u32 msi_media_error(const CfbCursor *cursor) {
    return cursor->io ? 1619 : cursor->limit ? 50 : MsiInvalid;
}
static CfbCursor *msi_cursor;
static u32 msi_media_info(u64 out) {
    if (!media_path)
        return 1619;
    if (!msi_cursor || !msi_books)
        return 8;
    for (unsigned i = 0; i < MsiBooks; i++) {
        MsiData *db = msi_books + i;
        if (db->refs)
            continue;
        CfbCursor *c = msi_cursor;
        const MsiText label = MSI_LITERAL("\005SummaryInformation");
        unsigned n;
        db->refs = 1;
        if (!msi_media_root(c) || !cf_read(c, label.s, label.n, db->file, sizeof(db->file), &n) ||
            !msi_info_read(db, &db->summary, db->file, n)) {
            msi_drop(db);
            return msi_media_error(c);
        }
        return msi_publish_book(i, MsiSummary, out);
    }
    return 8;
}
