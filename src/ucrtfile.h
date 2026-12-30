// Windows mode words belong to the virtual CRT. Do not pass them, or any
// part of a guest file name, to the host's open or seek system calls.
enum {
    UAppend = 8,
    UCommit = 0x100000,
    UNoCommit = 0x200000,
    UNoInherit = 0x80,
    UCreate = 0x100,
    UTruncate = 0x200,
    UExclusive = 0x400,
    UShareDenyBoth = 0x10,
    UShareDenyWrite = 0x20,
    UShareDenyRead = 0x30,
    UShareAll = 0x40
};
static u32 ucrt_default_mode = CrtText;
static int ucrt_commit_mode(u32 flags) {
    if (flags & (UCommit | UNoCommit))
        return !!(flags & UCommit);
    return startup_data && load(startup_data + StartupCommit, 4);
}
static u32 ucrt_flush_port(UcrtPort *p);
static u32 ucrt_fmode(unsigned id, u64 value) {
    if (id == Api_get_fmode) {
        if (!value)
            return universal_error(22), 22;
        save(value, 4, ucrt_default_mode);
    } else {
        u32 mode = value;
        if (mode && mode != CrtText && mode != CrtBinary)
            return universal_error(22), 22;
        ucrt_default_mode = mode;
    }
    return 0;
}
static u32 ucrt_dos_error(u32 status) {
    u32 code;
    switch (status) {
    case 2:
    case 3:
    case 15:
    case 53:
    case 123:
    case 206:
        code = 2;
        break;
    case 4:
        code = 24;
        break;
    case 5:
    case 19:
    case 32:
    case 33:
        code = 13;
        break;
    case 6:
        code = 9;
        break;
    case 8:
    case 14:
        code = 12;
        break;
    case 80:
    case 183:
        code = 17;
        break;
    case 112:
        code = 28;
        break;
    default:
        code = 22;
    }
    save(universal_errors() + 4, 4, status);
    universal_error(code);
    return code;
}
static int ucrt_parse_mode(u64 address, int wide, u32 *flags) {
    u32 width = wide ? 2 : 1;
    if (!address)
        return 0;
    unsigned i = 0;
    u32 c;
    while (i < 32 && (c = crt_unit(address, width, i++)) == ' ') {
    }
    if (i == 32)
        return 0;
    u32 f;
    switch (c) {
    case 'r':
        f = 0;
        break;
    case 'a':
        f = 1 | UCreate | UAppend;
        break;
    case 'w':
        f = 1 | UCreate | UTruncate;
        break;
    default:
        return 0;
    }
    for (; i < 32; i++) {
        c = crt_unit(address, width, i);
        switch (c) {
        case 0:
            *flags = f;
            return 1;
        case ' ':
            break;
        case '+':
            if ((f & 3) == 2)
                return 0;
            f = (f & ~3u) | 2;
            break;
        case 'x':
            if (!(f & UTruncate) || (f & UExclusive))
                return 0;
            f |= UExclusive;
            break;
        case 'b':
        case 't':
            if (f & (CrtText | CrtBinary))
                return 0;
            f |= c == 'b' ? CrtBinary : CrtText;
            break;
        case 'c':
        case 'n':
            if (f & (UCommit | UNoCommit))
                return 0;
            f |= c == 'c' ? UCommit : UNoCommit;
            break;
        case 'N':
            f |= UNoInherit;
            break;
        default:
            fail("unsupported UCRT file mode", c);
        }
    }
    return 0;
}
// The broker enforces both sides of the sharing check before any truncate.
// Resolve only ordinary files in the private volume. Device and UNC paths
// need different contracts, so they never enter the descriptor table here.
static u32 ucrt_acquire(u64 address, int wide, u32 flags, u32 sharing, u32 permissions, int stream,
                        unsigned *number) {
    if (!address || (flags & 3) == 3 || (flags & (CrtText | CrtBinary)) == (CrtText | CrtBinary) ||
        ((flags & UTruncate) && !(flags & 3)) || ((flags & UExclusive) && !(flags & UCreate)))
        return universal_error(22), 22;
    if (flags &
        ~(3u | UAppend | UNoInherit | UCreate | UTruncate | UExclusive | CrtText | CrtBinary))
        fail("unsupported UCRT descriptor flags", flags);
    u32 rights = (flags & 3) + 1;
    unsigned share;
    switch (sharing) {
    case UShareDenyBoth:
        share = 0;
        break;
    case UShareDenyWrite:
        share = 1;
        break;
    case UShareDenyRead:
        share = 2;
        break;
    case UShareAll:
        share = 3;
        break;
    default:
        return universal_error(22), 22;
    }
    unsigned fd = 0;
    while (fd < UcrtPorts && ucrt_ports[fd].active)
        fd++;
    if (fd == UcrtPorts)
        return universal_error(24), 24;
    ResolvedPath path;
    if (!resolve_path(address, wide, 0, &path))
        return ucrt_dos_error(last_error);
    if (!path.relative.ch[0] || path.trailing)
        return ucrt_dos_error(5);
    u32 disposition;
    if (flags & UCreate)
        disposition = flags & UExclusive ? 1 : flags & UTruncate ? 2 : 4;
    else
        disposition = flags & UTruncate ? 5 : 3;
    if ((flags & UCreate) && !(permissions & 0x80))
        disposition |= CreateReadOnly;
    u32 access = (rights & 1 ? 0x80000000u : 0) | (rights & 2 ? 0x40000000u : 0);
    Message m = {.op = OpenDisk,
                 .a = disk_access(access) | ReadMetadata | 0x100000,
                 .b = share,
                 .c = disposition};
    put_path(&m, &path.relative);
    u64 handle = rpc(&m);
    if (handle == ~0ul)
        return ucrt_dos_error(last_error);
    u32 mode = flags & (CrtText | CrtBinary);
    if (!mode)
        mode = ucrt_default_mode == CrtBinary ? CrtBinary : CrtText;
    ucrt_ports[fd] =
        (UcrtPort){.guard = {.address = ucrt_streams + fd * 8, .internal = 1, .critical = 1},
                   .handle = handle,
                   .active = 1,
                   .stream = stream,
                   .rights = rights,
                   .mode = mode,
                   .append = !!(flags & UAppend)};
    *number = fd;
    return 0;
}
static u64 ucrt_open(unsigned id, const u64 *a) {
    int secure = id == Apifopen_s || id == Api_wfopen_s || id == Api_sopen_s || id == Api_wsopen_s;
    int wide = id == Api_wfopen || id == Api_wfopen_s || id == Api_wfsopen || id == Api_wopen ||
               id == Api_wsopen || id == Api_wsopen_s;
    int stream = id == Apifopen || id == Api_wfopen || id == Apifopen_s || id == Api_wfopen_s ||
                 id == Api_fsopen || id == Api_wfsopen;
    u64 result = secure ? *a++ : 0;
    if (secure) {
        if (!result)
            return universal_error(22), 22;
        save(result, stream ? 8 : 4, stream ? 0 : UniversalEof);
    }
    u32 flags = 0, sharing = UShareAll, permissions = 0x180;
    if (stream) {
        if (!ucrt_parse_mode(a[1], wide, &flags)) {
            universal_error(22);
            return secure ? 22 : 0;
        }
        if (secure)
            sharing = (flags & 3) ? UShareDenyBoth : UShareDenyWrite;
        if (id == Api_fsopen || id == Api_wfsopen)
            sharing = a[2];
    } else {
        flags = a[1];
        int simple = id == Api_open || id == Api_wopen;
        if (!simple)
            sharing = a[2];
        if (flags & UCreate)
            permissions = a[simple ? 2 : 3];
    }
    unsigned fd = 0;
    u32 open_flags = stream ? flags & ~(UCommit | UNoCommit) : flags;
    u32 code = ucrt_acquire(a[0], wide, open_flags, sharing, permissions, stream, &fd);
    if (code)
        return secure ? code : stream ? 0 : UniversalEof;
    ucrt_ports[fd].commit = stream && ucrt_commit_mode(flags);
    u64 value = stream ? ucrt_ports[fd].guard.address : fd;
    if (!secure)
        return value;
    save(result, stream ? 8 : 4, value);
    return 0;
}
static u64 ucrt_name(unsigned id, const u64 *a) {
    int rename = id == Apirename || id == Api_wrename;
    int wide = id == Api_wrename || id == Api_wremove;
    unsigned api =
        rename ? (wide ? ApiMoveFileW : ApiMoveFileA) : (wide ? ApiDeleteFileW : ApiDeleteFileA);
    if (disk_api(api, a))
        return 0;
    ucrt_dos_error(last_error);
    return UniversalEof;
}
static void ucrt_drop_input(UcrtPort *p) {
    p->used = p->next = p->pushed = p->ctrl_z = p->eof = 0;
}
static u32 ucrt_pending(UcrtPort *p) {
    return p->used - p->next + !!p->pushed;
}
static u64 ucrt_offset(UcrtPort *p, u32 op, u64 offset, u32 origin, int narrow) {
    if (p->handle < FirstFile || screen_range(p->handle)) {
        universal_error(9);
        return ~0ul;
    }
    Message m = {.op = op, .value = p->handle, .a = offset, .b = offset >> 32, .c = origin};
    if (narrow && op == SeekDisk)
        m.seek_format = SeekSignedLong;
    if (!rpc(&m)) {
        if (last_error == 534 && narrow)
            return universal_error(22), ~0ul;
        ucrt_dos_error(last_error);
        return ~0ul;
    }
    u64 value = ((u64)m.b << 32) | m.a;
    if (narrow && value > 0x7fffffffu)
        return universal_error(22), ~0ul;
    return value;
}
static u64 ucrt_position(UcrtPort *p, u32 op, u64 offset, u32 origin) {
    return ucrt_offset(p, op, offset, origin, 0);
}
static int ucrt_reposition(UcrtPort *p, u64 offset, u32 origin) {
    if (origin == 1) {
        u32 pending = ucrt_pending(p);
        if ((offset >> 63) && offset - pending < (1ul << 63))
            return universal_error(22), 0;
        offset -= pending;
    }
    if (ucrt_position(p, SeekDisk, offset, origin) == ~0ul)
        return 0;
    ucrt_drop_input(p);
    return 1;
}
static u64 ucrt_file_locked(UcrtPort *p, unsigned id, const u64 *a) {
    switch (id) {
    case Api_fdopen:
    case Api_wfdopen: {
        u32 flags;
        if (p->stream || !ucrt_parse_mode(a[1], id == Api_wfdopen, &flags) ||
            (((flags & 3) + 1) & ~p->rights))
            return universal_error(22);
        p->stream = 1;
        p->commit = ucrt_commit_mode(flags);
        return p->guard.address;
    }
    case Apifclose:
    case Api_close:
        if (p->guard.depth != 1 || has_waiters(&p->guard))
            fail("closing a contended UCRT stream", p->guard.address);
        u32 status = id == Apifclose && p->commit ? ucrt_flush_port(p) : 0;
        if (!invoke(ApiCloseHandle, p->handle, 0, 0, 0, 0))
            return ucrt_dos_error(last_error), UniversalEof;
        p->active = p->stream = 0;
        return status;
    case Api_commit: {
        Message m = {.op = FlushDisk, .value = p->handle};
        if (p->handle < FirstFile)
            return universal_error(9), UniversalEof;
        if (!rpc(&m))
            return ucrt_dos_error(last_error), UniversalEof;
        return 0;
    }
    case Api_lseek:
    case Api_lseeki64: {
        u64 pos = ucrt_offset(p, SeekDisk, id == Api_lseek ? (u64)(int)a[1] : a[1], a[2],
                              id == Api_lseek);
        if (pos != ~0ul)
            ucrt_drop_input(p);
        return pos;
    }
    case Apifseek:
    case Api_fseeki64:
        return ucrt_reposition(p, id == Apifseek ? (u64)(int)a[1] : a[1], a[2]) ? 0 : UniversalEof;
    case Apifsetpos:
        return ucrt_reposition(p, load(a[1], 8), 0) ? 0 : UniversalEof;
    case Apirewind:
        if (ucrt_reposition(p, 0, 0))
            p->fault = 0;
        return 0;
    case Apiftell:
    case Api_ftelli64:
    case Apifgetpos: {
        u64 pos = ucrt_position(p, CursorDisk, 0, 0);
        if (pos == ~0ul)
            return ~0ul;
        u32 pending = ucrt_pending(p);
        if (pos < pending)
            return universal_error(22), ~0ul;
        pos -= pending;
        if (id == Apiftell && pos > 0x7fffffffu)
            return universal_error(22), ~0ul;
        if (id != Apifgetpos)
            return pos;
        save(a[1], 8, pos);
        return 0;
    }
    case Api_tell:
    case Api_telli64:
        return ucrt_offset(p, CursorDisk, 0, 0, id == Api_tell);
    case Api_filelength:
    case Api_filelengthi64:
        // A small file can still have an unrepresentable current
        // position. The 32-bit form must also be able to retain it.
        if (id == Api_filelength && ucrt_offset(p, CursorDisk, 0, 0, 1) == ~0ul)
            return ~0ul;
        return ucrt_offset(p, SizeDisk, 0, 0, id == Api_filelength);
    case Api_eof: {
        u64 pos = ucrt_position(p, CursorDisk, 0, 0);
        if (pos == ~0ul)
            return UniversalEof;
        u64 size = ucrt_position(p, SizeDisk, 0, 0);
        return size == ~0ul ? UniversalEof : pos == size;
    }
    default:
        fail("unsupported UCRT stream operation", id);
    }
}
