// Only an immutable, registered product may hold a broker file open
// past MsiOpenProduct. Each book has its own sector map and read budget.
// A product, a database and all of its views share that one reference.
typedef struct {
    MsiCatalog catalog;
    u64 handle;
    u32 size;
} MsiCached;
static MsiCached *msi_cached;
static MsiCached *msi_cache_reader(unsigned index) {
    return index < MsiBooks && msi_cached && msi_cached[index].size ? msi_cached + index : 0;
}
static void msi_cache_release(MsiData *db) {
    MsiCached *reader = msi_cache_reader(db - msi_books);
    if (reader) {
        if (msi_finish_read(reader->handle, 0))
            fail("lost MSI product cache reference", reader->handle);
        memset(reader, 0, sizeof(*reader));
    }
}
static u32 msi_cache_fetch(void *arg, u32 offset, u8 *out, u32 n) {
    MsiCached *reader = arg;
    Message m;
    if (n > sizeof(m.data) || offset > reader->size || n > reader->size - offset ||
        binary_read(&m, reader->handle, offset, n))
        return 0;
    memcpy(out, m.data, n);
    return reader->size;
}
// Acquire the open on success and on parse failure. The caller always
// drops its book reference on failure, including partial catalog loads.
static u32 msi_cache_open(unsigned index, u64 handle) {
    if (!msi_cached)
        return msi_finish_read(handle, 8);
    Message m = {.op = SizeDisk, .value = handle};
    if (!rpc(&m))
        return msi_finish_read(handle, 1619);
    if (m.b || m.a > ProductCacheLimit || m.a <= CfbBytes)
        return msi_finish_read(handle, 50);
    MsiCached *reader = msi_cached + index;
    reader->handle = handle;
    reader->size = m.a;
    MsiCatalog *s = &reader->catalog;
    MsiData *db = msi_books + index;
    if (!msi_catalog_info(&s->cf, db, msi_cache_fetch, reader) || !msi_catalog_schema(s, db))
        return msi_media_error(&s->cf);
    MsiTable *props = msi_table(db, MSI_LITERAL("Property"));
    return props ? msi_catalog_load(s, db, props) : MsiInvalid;
}
