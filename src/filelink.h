// A separate diagnostic on the caller's own virtual file handle. Use
// bounded positional reads through the ordinary file broker. Never use
// host paths, the DLL loader, or a mapping of the inspected image.
enum { FileLinkReads = 12 };
_Static_assert(FileLinkReads *FileBytes <= 3 * PipeBurst / 4, "leave room for other RPCs");
typedef struct {
    u32 offset, size;
} LinkPage;
typedef struct {
    u64 handle;
    u32 length, status, reads, next;
    // Ordinary PE checks use two full inline buffers. For compact
    // directories the caller lends a message for I/O, allowing the same
    // storage to hold four half-pages without caching across file opens.
    Message *scratch;
    Message pages[2];
    LinkPage cache[4];
} FileLink;
static int file_link_read(void *arg, unsigned offset, void *dest, unsigned n) {
    FileLink *f = arg;
    if (offset > f->length || n > f->length - offset)
        return 0;
    u8 *p = dest;
    unsigned compact = f->scratch != 0;
    unsigned window = FileBytes >> compact, entries = 2u << compact;
    while (n) {
        unsigned i = 0;
        while (i < entries && offset - f->cache[i].offset >= f->cache[i].size)
            i++;
        int miss = i == entries;
        if (miss) {
            if (f->reads == FileLinkReads) {
                f->status = 50;
                return 0;
            }
            f->reads++;
            i = f->next;
            f->next = (i + 1) % entries;
        }
        // Alternate full-size pages so a thunk and its name can be
        // traversed together. Compact reads use FIFO within the same 8 KiB.
        if (!compact)
            f->next = 1 - i;
        LinkPage *q = f->cache + i;
        Message *page = f->pages + (i >> compact);
        u8 *data = page->data + (compact && (i & 1) ? window : 0);
        if (miss) {
            q->offset = offset - offset % window;
            q->size = f->length - q->offset;
            if (q->size > window)
                q->size = window;
            f->status = binary_read(compact ? f->scratch : page, f->handle, q->offset, q->size);
            if (f->status) {
                q->size = 0;
                return 0;
            }
            if (compact)
                memcpy(data, f->scratch->data, q->size);
        }
        unsigned at = offset - q->offset, part = q->size - at;
        if (part > n)
            part = n;
        memcpy(p, data + at, part);
        offset += part;
        p += part;
        n -= part;
    }
    return 1;
}
