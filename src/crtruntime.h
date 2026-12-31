// The legacy CRT owns a separate class of guest blocks. Its errno pointer
// is guest-writable and tied to the lifetime of the calling guest thread.
static u64 crt_errno_address(void) {
    GuestThread *t = threads + running;
    if (!t->crt_errno) {
        Block *slot = allocate(8, CrtStorage);
        if (!slot)
            fail("no guest errno storage", running);
        t->crt_errno = address_of(slot);
    }
    return t->crt_errno;
}
static u64 crt_error(u32 code) {
    save(crt_errno_address(), 4, code);
    return 0;
}
static u64 crt_allocate(unsigned id, const u64 *a) {
    if (id == Apifree && !a[0])
        return 0;
    if (id == Apifree || (id == Apirealloc && a[0])) {
        Block *b = by_handle(a[0]);
        if (!b || b->kind != CrtAllocation)
            fail("invalid CRT allocation", a[0]);
        if (id == Apifree || !a[1]) {
            discard(b);
            return 0;
        }
        u64 result = resize_heap(b, a[1], 0);
        return result ? result : crt_error(12);
    }
    u64 bytes = id == Apirealloc ? a[1] : a[0];
    if (id == Apicalloc) {
        if (bytes && a[1] > HeapBytes / bytes)
            return crt_error(12);
        bytes *= a[1];
    }
    Block *b = allocate(bytes, CrtAllocation);
    return b ? address_of(b) : crt_error(12);
}
static u64 crt_transfer(unsigned id, u64 dst, u64 src, u64 size) {
    if (!size)
        return dst;
    if (size > 0xffffffffu)
        fail("CRT transfer size", size);
    int fill = id == Apimemset;
    io_buffer(dst, size, W);
    if (!fill)
        io_buffer(src, size, R);
    if (dst - VIEW_BASE >= VIEW_SPAN && (fill || src - VIEW_BASE >= VIEW_SPAN)) {
        u8 *target = access_at(dst, size, W);
        if (fill)
            memset(target, (u8)src, size);
        else
            memmove(target, access_at(src, size, R), size);
        return dst;
    }
    // Never retain one broker grant across a second mapped access.
    u8 buffer[ViewTransfer];
    int backwards = !fill && dst > src && dst - src < size;
    for (u64 done = 0; done < size;) {
        u32 part = size - done > sizeof buffer ? sizeof buffer : size - done;
        u64 offset = backwards ? size - done - part : done;
        if (fill)
            memset(buffer, (u8)src, part);
        else
            copy_buffer(src + offset, buffer, part, R);
        copy_buffer(dst + offset, buffer, part, W);
        done += part;
    }
    return dst;
}
static u64 crt_initializers(unsigned id, u64 start, u64 end) {
    if ((start | end) & 7 || end - start > 1024 * 8)
        fail("CRT initializer range", start);
    if (start != end)
        access_at(start, end - start, R);
    for (u64 p = start; p < end; p += 8) {
        u64 target = load(p, 8);
        if (!target)
            continue;
        access_at(target, arm ? 4 : 1, X);
        u32 status = call_guest4(target, 0, 0, 0, 0);
        if (id == Api_initterm_e && status)
            return status;
    }
    return 0;
}
#include "crtlock.h"
#include "crtoutput.h"
#include "crtformat.h"
static u64 crt_api(unsigned id, const u64 *a) {
    switch (id) {
    case Api__iob_func:
        return crt_iob();
    case Api_fileno:
        return crt_fileno(a[0]);
    case Api_get_osfhandle:
        return crt_oshandle(a[0]);
    case Api_lock:
    case Api_unlock:
    case Api_lock_file:
    case Api_unlock_file:
        return crt_lock(id, a[0]);
    case Apifflush:
        return crt_flush(a[0]);
    case Apifwrite:
        return crt_write(a);
    case Api_setmode:
        return crt_mode(a[0], a[1]);
    case Apiferror:
    case Apiclearerr:
        return crt_error_flag(id, a[0]);
    case Apifprintf:
    case Apivfprintf:
        return crt_print(id, a);
    case Apiabort:
        finish_process(3);
    case Api_resetstkoflw: {
        StackGuarantee *g = guarantees + running;
        // Only re-establish the guard once execution has unwound above
        // the guaranteed pages. Never hide a currently active frame.
        if (exception_depth || !g->bytes || !g->tripped || !fits_stack_guarantee(g->bytes))
            return 0;
        g->tripped = 0;
        refresh_stack_limit(running);
        return 1;
    }
    case Api_errno:
        return crt_errno_address();
    case Api_get_errno:
        if (!a[0])
            return 22;
        save(a[0], 4, load(crt_errno_address(), 4));
        return 0;
    case Api_set_errno:
        return crt_error(a[0]);
    case Apimalloc:
    case Apicalloc:
    case Apirealloc:
    case Apifree:
        if (id != Apifree)
            crt_errno_address();
        return crt_allocate(id, a);
    case Apimemcpy:
    case Apimemmove:
    case Apimemset:
        return crt_transfer(id, a[0], a[1], a[2]);
    case Api_initterm:
    case Api_initterm_e:
        return crt_initializers(id, a[0], a[1]);
    default:
        fail("unsupported CRT function", id);
    }
}
