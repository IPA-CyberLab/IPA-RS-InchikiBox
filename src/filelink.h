// A separate diagnostic on the caller's own virtual file handle. Use
// bounded positional reads through the ordinary file broker. Never use
// host paths, the DLL loader, or a mapping of the inspected image.
enum { FileLinkReads = 12 };
_Static_assert(FileLinkReads *FileBytes <= 3 * PipeBurst / 4, "leave room for other RPCs");
typedef struct {
    u32 offset, size;
    Message page;
} LinkPage;
typedef struct {
    u64 handle;
    u32 length, status, reads, next;
    int compact;
    LinkPage cache[2];
} FileLink;
static int file_link_read(void *arg, unsigned offset, void *dest, unsigned n) {
    FileLink *f = arg;
    if (offset > f->length || n > f->length - offset)
        return 0;
    u8 *p = dest;
    while (n) {
        // Import thunks and their strings can occupy separate pages.
        // Keep the most recently used page of each alternating pair.
        unsigned i = 0;
        while (i < 2 && offset - f->cache[i].offset >= f->cache[i].size)
            i++;
        if (i == 2) {
            if (f->reads == FileLinkReads) {
                f->status = 50;
                return 0;
            }
            f->reads++;
            i = f->next;
            LinkPage *q = f->cache + i;
            // Icon directories and image rows are usually far apart.
            // Bound read-ahead for those queries without changing the
            // maximum request count or the broker credit per byte.
            unsigned window = f->compact ? FileBytes / 2 : FileBytes;
            q->offset = offset - offset % window;
            q->size = f->length - q->offset;
            if (q->size > window)
                q->size = window;
            f->status = binary_read(&q->page, f->handle, q->offset, q->size);
            if (f->status)
                return 0;
        }
        f->next = 1 - i;
        const LinkPage *q = f->cache + i;
        unsigned at = offset - q->offset, part = q->size - at;
        if (part > n)
            part = n;
        memcpy(p, q->page.data + at, part);
        offset += part;
        p += part;
        n -= part;
    }
    return 1;
}
