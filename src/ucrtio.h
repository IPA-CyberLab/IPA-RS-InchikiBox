// The pointer returned to the guest is an opaque token in guest memory.
// No host descriptor or stream metadata is taken from its contents.
enum { UniversalEof = 0xffffffffu, ReadAhead = 512, UcrtPorts = 32 };
typedef struct {
    LocalGuard guard;
    u64 handle;
    u32 mode, fault, eof, ctrl_z;
    u32 next, used, pushed;
    u8 active, stream, rights, append, commit;
    u8 bytes[ReadAhead];
} UcrtPort;
static UcrtPort ucrt_ports[UcrtPorts];
static u64 ucrt_streams;
static void ucrt_init_streams(void) {
    if (ucrt_streams)
        return;
    Block *b = allocate(8 * UcrtPorts, CrtStorage);
    if (!b)
        fail("no UCRT standard streams", CrtStreams);
    ucrt_streams = address_of(b);
    for (unsigned i = 0; i < CrtStreams; i++) {
        ucrt_ports[i] =
            (UcrtPort){.guard = {.address = ucrt_streams + 8 * i, .critical = 1, .internal = 1},
                       .handle = standard[i],
                       .active = 1,
                       .stream = 1,
                       .rights = i ? 2 : 1,
                       .mode = CrtText};
    }
}
static u32 ucrt_index(u64 address) {
    u64 delta = address - ucrt_streams;
    if (!ucrt_streams || delta >= 8 * UcrtPorts || delta % 8 || !ucrt_ports[delta / 8].active ||
        !ucrt_ports[delta / 8].stream)
        fail("unknown UCRT stream", address);
    return delta / 8;
}
static u32 ucrt_problem(UcrtPort *p, u32 code, int stream) {
    if (stream)
        p->fault = code;
    universal_error(code);
    return UniversalEof;
}
#include "ucrtfile.h"
static u32 ucrt_emit(UcrtPort *p, u64 guest, const u8 *bytes, u32 length, int stream) {
    if (!length)
        return 0;
    u32 problem = crt_output_port(p->rights & 2, p->handle);
    if (!problem && p->next != p->used && !p->append && !ucrt_reposition(p, 0, 1))
        return ucrt_problem(p, 22, stream), 0;
    if (p->append)
        ucrt_drop_input(p);
    u32 n = problem ? 0
                    : crt_send(p->handle, p->mode == CrtText, p->append, guest, bytes, length,
                               &problem);
    if (problem)
        ucrt_problem(p, problem, stream);
    return n;
}
// This worker asks its broker for at most one bounded fragment at a time.
// Keep unread bytes in their original form, including an unmatched CR.
static int ucrt_refill(UcrtPort *p, unsigned take, int stream) {
    u64 handle = p->handle;
    if (!(p->rights & 1))
        return ucrt_problem(p, 9, stream), -2;
    int disk = handle >= FirstFile;
    if (disk) {
        Message kind = {.op = TypeDisk, .value = handle};
        if (screen_range(handle) || !rpc(&kind))
            return ucrt_problem(p, 9, stream), -2;
        if (kind.a != 1)
            return ucrt_problem(p, 40, stream), -2;
    } else if (!check_stream(handle, 1))
        return ucrt_problem(p, 9, stream), -2;
    Message m = {.op = disk ? ReadDisk : Input, .n = take, .value = disk ? handle : 0};
    int ok = rpc(&m);
    if (disk && !ok)
        return ucrt_problem(p, last_error == 5 ? 13 : 9, stream), -2;
    if (m.n > take || m.n > sizeof p->bytes)
        fail("UCRT read length", m.n);
    if (!m.n)
        return -1;
    memcpy(p->bytes, m.data, m.n);
    p->next = 0;
    p->used = m.n;
    return 0;
}
static int ucrt_byte(UcrtPort *p, unsigned request, int stream) {
    if (stream && p->pushed) {
        u8 ch = p->pushed - 1;
        p->pushed = 0;
        return ch;
    }
    if (p->ctrl_z || (stream && p->eof))
        return -1;
    if (p->next == p->used) {
        int status = ucrt_refill(p, request, stream);
        if (status)
            return status;
    }
    int c = p->bytes[p->next++];
    if (p->mode == CrtBinary)
        return c;
    if (c == 26) {
        p->ctrl_z = 1;
        return -1;
    }
    if (c == '\r') {
        if (p->next == p->used) {
            int status = ucrt_refill(p, 1, stream);
            if (status)
                return status == -1 ? '\r' : status;
        }
        if (p->bytes[p->next] == '\n') {
            p->next++;
            c = '\n';
        }
    }
    return c;
}
static u64 ucrt_read(UcrtPort *p, unsigned id, u64 dst, u32 n) {
    int stream = id != Api_read;
    int line = id == Apifgets;
    u32 done = 0;
    while (done < n) {
        // _read may return a short fragment. A final CR with prior
        // data can be resolved by the next request without blocking.
        if (!stream && done &&
            (p->next == p->used ||
             (p->mode == CrtText && p->next + 1 == p->used && p->bytes[p->next] == '\r')))
            break;
        int c = ucrt_byte(p, stream || n > ReadAhead ? ReadAhead : n, stream);
        if (c < 0) {
            if (stream && c == -1)
                p->eof = 1;
            if (c == -2 && !stream && !done)
                return UniversalEof;
            break;
        }
        save(dst + done++, 1, c);
        if (line && c == '\n')
            break;
    }
    if (line) {
        if (!done && n)
            return 0;
        save(dst + done, 1, 0);
        return dst;
    }
    return done;
}
static u64 ucrt_character(UcrtPort *p) {
    int c = ucrt_byte(p, ReadAhead, 1);
    if (c == -1)
        p->eof = 1;
    return c < 0 ? UniversalEof : (u32)c;
}
static u64 ucrt_block(UcrtPort *p, unsigned id, const u64 *a) {
    int stream = id == ApiUcrtFwrite || id == Apifread;
    int reading = id == Api_read || id == Apifread;
    u64 size = stream ? a[1] : 1;
    u64 count = stream ? a[2] : (u32)a[2];
    u64 data = stream ? a[0] : a[1];
    if (!size || !count)
        return 0;
    if (!data || count > (stream ? UniversalEof : 0x7fffffffu) / size) {
        ucrt_problem(p, 22, stream);
        return stream ? 0 : UniversalEof;
    }
    u32 bytes = size * count;
    io_buffer(data, bytes, reading ? W : R);
    if (reading)
        return ucrt_read(p, id, data, bytes) / size;
    u32 sent = ucrt_emit(p, data, 0, bytes, stream);
    return !stream && !sent ? UniversalEof : sent / size;
}
// Bit 0 preserves the historical non-terminating _vsnprintf convention,
// bit 1 requests the length and termination semantics of C99 vsnprintf.
static u32 ucrt_format_buffer(const u64 *a) {
    if (a[0] > 2 || a[4])
        fail("unsupported UCRT buffer format options or locale", a[4] ? a[4] : a[0]);
    u32 n = crt_render(a[3], a[5], 1);
    u64 cap = a[2], dst = a[1];
    if (!dst) {
        if (cap)
            return universal_error(22), UniversalEof;
        return n;
    }
    int legacy = a[0] == 1;
    u64 take = n;
    if (n >= cap)
        take = legacy || !cap ? cap : cap - 1;
    if (take) {
        io_buffer(dst, take, W);
        copy_buffer(dst, crt_printed, take, W);
    }
    if (take < cap)
        save(dst + take, 1, 0);
    if (a[0] == 2)
        return n;
    if (legacy)
        return n > cap ? UniversalEof : n;
    return n >= cap ? UniversalEof - 1 : n;
}
static u32 ucrt_flush_port(UcrtPort *p) {
    // Output goes to the broker synchronously. A lock acquisition orders
    // this call after any writer and the handle must still be usable.
    int problem = (p->rights & 2) ? crt_output_port(1, p->handle) : 0;
    if (problem)
        return ucrt_problem(p, problem, 1);
    if (p->commit && (p->rights & 2) && p->handle >= FirstFile) {
        Message m = {.op = FlushDisk, .value = p->handle};
        if (!rpc(&m))
            return ucrt_problem(p, ucrt_dos_error(last_error), 1);
    }
    return 0;
}
static u64 ucrt_locked(UcrtPort *p, unsigned id, const u64 *a) {
    switch (id) {
    case ApiUcrtSetMode: {
        u32 old = p->mode, mode = a[1];
        if (mode != CrtText && mode != CrtBinary)
            return ucrt_problem(p, 22, 0);
        p->mode = mode;
        return old;
    }
    case ApiUcrtFerror:
        return p->fault != 0;
    case Apifeof:
        return p->eof;
    case ApiUcrtClearerr:
        p->fault = p->eof = 0;
        return 0;
    case ApiUcrtFlush:
        return ucrt_flush_port(p);
    case Api_write:
    case Api_read:
    case Apifread:
    case ApiUcrtFwrite:
        return ucrt_block(p, id, a);
    case Apifputs:
    case Apiputs: {
        u32 n = crt_length(a[0], 1, ~0ul);
        if (ucrt_emit(p, a[0], 0, n, 1) != n)
            return UniversalEof;
        u8 lf = '\n';
        if (id == Apiputs && !ucrt_emit(p, 0, &lf, 1, 1))
            return UniversalEof;
        return 0;
    }
    case Apifputc:
    case Apiputc:
    case Apiputchar: {
        u8 ch = a[0];
        return ucrt_emit(p, 0, &ch, 1, 1) ? ch : UniversalEof;
    }
    case Apifgetc:
    case Apigetc:
    case Apigetchar:
        return ucrt_character(p);
    case Apiungetc:
        if ((u32)a[0] == UniversalEof || p->pushed)
            return UniversalEof;
        p->pushed = (u8)a[0] + 1;
        p->eof = 0;
        return (u8)a[0];
    case Apifgets: {
        u32 n = a[1];
        if (!n || n >> 31 || !a[0])
            return universal_error(22);
        return ucrt_read(p, id, a[0], n - 1);
    }
    case Api__stdio_common_vfprintf: {
        if (a[0] || a[3])
            fail("unsupported UCRT stream format options or locale", a[3] ? a[3] : a[0]);
        u32 n = crt_render(a[2], a[4], 1);
        return ucrt_emit(p, 0, crt_printed, n, 1) == n ? n : UniversalEof;
    }
    default:
        return ucrt_file_locked(p, id, a);
    }
}
static u64 ucrt_io(unsigned id, const u64 *a) {
    if (id == Api__stdio_common_vsprintf)
        return ucrt_format_buffer(a);
    ucrt_init_streams();
    unsigned fd;
    switch (id) {
    case Apifopen:
    case Api_wfopen:
    case Apifopen_s:
    case Api_wfopen_s:
    case Api_fsopen:
    case Api_wfsopen:
    case Api_open:
    case Api_wopen:
    case Api_sopen:
    case Api_wsopen:
    case Api_sopen_s:
    case Api_wsopen_s:
        return ucrt_open(id, a);
    case Apiremove:
    case Api_wremove:
    case Apirename:
    case Api_wrename:
        return ucrt_name(id, a);
    case Api_set_fmode:
    case Api_get_fmode:
        return ucrt_fmode(id, a[0]);
    case Api__acrt_iob_func:
        if ((u32)a[0] >= CrtStreams)
            fail("UCRT standard stream number", a[0]);
        return ucrt_ports[(u32)a[0]].guard.address;
    case ApiUcrtFileno:
        return ucrt_index(a[0]);
    case Api_write:
    case Api_read:
    case ApiUcrtSetMode:
    case Api_fdopen:
    case Api_wfdopen:
    case Api_close:
    case Api_commit:
    case Api_lseek:
    case Api_lseeki64:
    case Api_tell:
    case Api_telli64:
    case Api_filelength:
    case Api_filelengthi64:
    case Api_eof:
    case ApiUcrtOsHandle:
        fd = a[0];
        if (fd >= UcrtPorts || !ucrt_ports[fd].active) {
            universal_error(9);
            if (id == Api_fdopen || id == Api_wfdopen)
                return 0;
            return ~0ul;
        }
        if (id == ApiUcrtOsHandle)
            return ucrt_ports[fd].handle;
        break;
    case Apifread:
    case ApiUcrtFwrite:
        fd = ucrt_index(a[3]);
        break;
    case Apifgets:
        fd = ucrt_index(a[2]);
        break;
    case Api__stdio_common_vfprintf:
    case Apifputs:
    case Apifputc:
    case Apiputc:
    case Apiungetc:
        fd = ucrt_index(a[1]);
        break;
    case Apiputs:
    case Apiputchar:
        fd = 1;
        break;
    case Apigetchar:
        fd = 0;
        break;
    case ApiUcrtFlush:
        if (!a[0]) {
            // Each lock is released before acquiring the next. Resume on
            // the contested lock only, without replaying previous writes.
            int resume = crt_reenter[running] != 0;
            for (unsigned i = 0; i < UcrtPorts; i++) {
                UcrtPort *p = ucrt_ports + i;
                if (!p->active || !p->stream || !(p->rights & 2))
                    continue;
                if (resume && crt_reenter[running] != &p->guard)
                    continue;
                resume = 0;
                if (!crt_enter(&p->guard))
                    return 0;
                u32 result = ucrt_flush_port(p);
                drop_guard(&p->guard, 0);
                if (result)
                    return result;
            }
            if (resume)
                fail("unexpected UCRT flush retry", running);
            return 0;
        }
        // fall through
    default:
        fd = ucrt_index(a[0]);
        break;
    }
    UcrtPort *p = ucrt_ports + fd;
    if (!p->active)
        return universal_error(9), UniversalEof;
    if (id == ApiUcrtUnlockFile) {
        drop_guard(&p->guard, 0);
        return 0;
    }
    if (!crt_enter(&p->guard) || id == ApiUcrtLockFile)
        return 0;
    u64 result = ucrt_locked(p, id, a);
    drop_guard(&p->guard, 0);
    return result;
}
