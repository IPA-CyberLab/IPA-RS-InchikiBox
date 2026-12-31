// Only the broker assigns file identities. A newly installed product
// receives a contiguous interval. Existing directories are never in it.
// No path or ownership mask for removal is supplied by a worker.
// The immutable MSI cache is the last object committed. Its existing
// identity anchors the interval, so only a count and bit set are stored.
enum { OwnershipBytes = 8 };
typedef struct {
    u64 first;
    u32 count, folders;
} ApplicationFiles;
static ApplicationFiles application_files;
static int application_index(const MemoryFile *file) {
    u64 delta = file->identity - application_files.first;
    return delta < application_files.count ? (int)delta : -1;
}
static int application_files_valid(void) {
    const ApplicationFiles *a = &application_files;
    const MemoryFile *cache = find_disk(&product_cache);
    if (!a->first || !a->count || a->count > PackageEntries || a->folders >> a->count ||
        a->first > last_file_index || a->count - 1 > last_file_index - a->first ||
        !saved_product.fields[ProductId].ch[0] || !product_valid_cache(cache) ||
        cache->identity != a->first + a->count - 1 || !archive_used || saved_service.bound)
        return 0;
    u32 pending = ((1u << a->count) - 1) & ~a->folders;
    for (unsigned i = 0; i < file_count; ++i) {
        const MemoryFile *f = files + i;
        int index = application_index(f);
        if (index < 0) {
            if (f->archive)
                return 0;
            continue;
        }
        u32 mask = 1u << index;
        if (a->folders & mask) {
            if (!f->directory || f->archive)
                return 0;
        } else {
            if (!(pending & mask) || f->directory || !f->archive || f->pending)
                return 0;
            pending &= ~mask;
        }
    }
    // A directory may already have gone away. No package file may be
    // missing and no ordinary data file can be affected by this record.
    return !pending;
}
static void save_application_files(u8 *out) {
    if (!application_files_valid())
        fail("application file ownership", application_files.first);
    encode(out, 4, application_files.count);
    encode(out + 4, 4, application_files.folders);
}
static void load_application_files(const u8 *in) {
    application_files.count = decode(in, 4);
    application_files.folders = decode(in + 4, 4);
    if (!application_files.count)
        fail("empty application file ownership", 0);
}
static void restore_application_files(unsigned pos) {
    if (!application_files.count)
        return;
    const MemoryFile *cache = find_disk(&product_cache);
    if (!cache || cache->identity < application_files.count)
        fail("invalid cache identity", pos);
    application_files.first = cache->identity - application_files.count + 1;
    if (!application_files_valid())
        fail("damaged application file ownership", pos);
}
