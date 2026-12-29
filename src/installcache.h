// No guest maps the broker's service reference or the verification window.
enum { BorrowedCode = WindowSize + CodePage };
_Static_assert(BorrowedCode < FullExeLimit, "borrowed interval fits a large service");
static struct {
    u8 *data, *window;
    unsigned bytes, filled;
    unsigned sealed, borrowed;
    u8 expected[32];
} service_cache;
static int same_digest(const u8 *a, const u8 *b) {
    unsigned difference = 0;
    for (unsigned i = 0; i < 32; ++i)
        difference |= a[i] ^ b[i];
    return !difference;
}
#include "verifyimages.h"
static int capture_service(unsigned pos, const u8 *row, unsigned n) {
    if (!service_cache.data || service_cache.sealed || service_cache.borrowed || !n ||
        pos > service_cache.bytes || n > service_cache.bytes - pos ||
        service_cache.bytes <= FullExeLimit || service_cache.bytes > LargeExeLimit ||
        pos != service_cache.filled)
        return 0;
    memcpy(service_cache.data + pos, row, n);
    service_cache.filled += n;
    return 1;
}
static int captured_service(void) {
    return service_cache.data && service_cache.data == approved[2].reference &&
           service_cache.bytes == approved[2].bytes && service_cache.bytes > FullExeLimit &&
           service_cache.bytes <= LargeExeLimit && service_cache.filled == service_cache.bytes && !service_cache.borrowed;
}
// The two programs are strictly sequential. Reuse a fixed prefix only
// after sealing, while the service worker is still behind its barrier.
static int lend_code_window(void) {
    if (!captured_service() || code_copy != service_cache.data ||
        service_cache.sealed || !review_begin())
        return 0;
    service_cache.sealed = 1;
    service_cache.borrowed = 1;
    return 1;
}
static u32 cache_read(const MemoryFile *file, unsigned pos, u8 *p, unsigned n) {
    if (file != &install_candidate || !service_cache.sealed || !captured_service() ||
        file->length != service_cache.bytes || pos > file->length || n > file->length - pos)
        return 193;
    memcpy(p, service_cache.data + pos, n);
    return 0;
}
static int restore_code_window(void) {
    if (!service_cache.borrowed || !service_cache.sealed ||
        !service_cache.data || code_copy != service_cache.data || approved[2].consumed ||
        service_cache.bytes != install_candidate.length || service_cache.bytes <= FullExeLimit ||
        !review_restore())
        return 0;
    service_cache.borrowed = 0;
    return captured_service();
}
