// Only local, absolute names on the caller's private synthetic volume.
// Open the .lnk itself through the same share/ACL checks as CreateFile.
// File contents supply no paths to this code.
_Static_assert(ShellLinkMax <= FileBytes, "shortcut fits one bounded transfer");
static u32 link_filename(u64 filename, Name *name) {
    if (!filename)
        return ComPointer;
    unsigned bytes;
    u8 source[520];
    if (!guest_text(&filename, 1, source, sizeof source, &bytes))
        return com_from_win32(last_error);
    if (bytes < 8 || decode(source + 2, 2) != ':' || decode(source + 4, 2) != '\\')
        return ComArgument;
    ResolvedPath path;
    if (!resolve_counted(source, bytes, 0, &path))
        return com_from_win32(last_error);
    if (!path.relative.ch[0] || path.trailing || path.form != DosPath)
        return ComArgument;
    *name = path.relative;
    return 0;
}
static u32 link_current_file(const ShellLinkObject *link, u64 result) {
    if (!result)
        return ComPointer;
    save(result, 8, 0);
    u8 text[PathUnits * 2];
    unsigned count;
    if (link->current.ch[0])
        count = full_path(&link->current, 0, text);
    else {
        static const u16 pattern[] = u"*.lnk";
        count = sizeof pattern / 2 - 1;
        memcpy(text, pattern, 2 * count);
    }
    encode(text + count * 2, 2, 0);
    u64 address = task_alloc((count + 1) * 2);
    if (!address)
        return ComNoMemory;
    memcpy(access_at(address, (count + 1) * 2, W), text, (count + 1) * 2);
    save(result, 8, address);
    return !link->current.ch[0];
}
static u32 link_load_file(ShellLinkObject *link, u64 filename, u32 mode) {
    Name path;
    u32 error = link_filename(filename, &path);
    if (error)
        return error;
    if ((mode & ~0x72u) || (mode & 0x70) > 0x40)
        return StorageBadFlag;
    // STGM_READ or STGM_READWRITE and one optional sharing selector.
    // With no sharing selector deny concurrent writers for this short read.
    static const unsigned masks[] = {1, 0, 1, 2, 3};
    u32 access = disk_access((mode & 2) ? 0xc0000000 : 0x80000000);
    Message m = {.op = OpenDisk, .a = access, .b = masks[mode >> 4], .c = 3};
    put_path(&m, &path);
    u64 h = rpc(&m);
    if (h == ~0ul)
        return com_from_win32(last_error);
    ShellLinkValues value;
    m = (Message){.op = SizeDisk, .value = h};
    if (!rpc(&m))
        error = com_from_win32(last_error);
    else if (m.b || !m.a || m.a > ShellLinkMax)
        error = ComFailed;
    else {
        unsigned n = m.a;
        m = (Message){.op = ReadAtDisk, .value = h, .n = n, .c = 1};
        if (!rpc(&m))
            error = com_from_win32(last_error);
        else if (m.n != n || shell_link_read(&value, m.data, n) != n)
            error = ComFailed;
    }
    m = (Message){.op = CloseObject, .value = h};
    if (!rpc(&m) && !error)
        error = com_from_win32(last_error);
    if (!error) {
        link->values = value;
        link->current = path;
        link->dirty = 0;
        link->save_pending = 0;
    }
    return error;
}
// Submit one complete serialization. The broker sees a bounded file
// operation; no COM interface, guest pointer or target path is trusted.
_Static_assert(2 + 2 * (NameUnits - 1) + ShellLinkMax <= FileBytes, "inline link save");
static u32 link_save_file(ShellLinkObject *link, u64 filename, int remember) {
    if (link->save_pending)
        return 0x80030005u; // NoScribble
    Name name;
    if (filename) {
        u32 error = link_filename(filename, &name);
        if (error)
            return error;
    } else {
        if (!link->current.ch[0])
            return 0x800300fcu; // STG_E_INVALIDNAME
        name = link->current;
        remember = 1;
    }
    Message m = {
        .op = OpenDisk, .a = disk_access(0x40000000) | ReadMetadata, .c = 2 | CreateWithData};
    unsigned length = 2 * units(&name);
    encode(m.data, 2, length);
    memcpy(m.data + 2, name.ch, length);
    unsigned n = link_serialize(&link->values, m.data + 2 + length);
    if (!n)
        return ComFailed;
    m.n = 2 + length + n;
    u64 handle = rpc(&m);
    if (handle == ~0ul)
        return com_from_win32(last_error);
    m = (Message){.op = CloseObject, .value = handle};
    if (!rpc(&m))
        return com_from_win32(last_error);
    if (remember) {
        link->current = name;
        link->dirty = 0;
        link->save_pending = 1;
    }
    return 0;
}
static u32 link_save_completed(ShellLinkObject *link, u64 filename) {
    if (filename) {
        Name name;
        u32 status = link_filename(filename, &name);
        if (status)
            return status;
        if (!same_disk_name(&name, &link->current))
            return ComArgument;
    }
    link->save_pending = 0;
    return 0;
}
static u32 link_file_call(ShellLinkObject *link, unsigned slot, const u64 *a) {
    if (slot == 5)
        return link_load_file(link, a[1], a[2]);
    if (slot == 6)
        return link_save_file(link, a[1], (u32)a[2]);
    if (slot == 7)
        return link_save_completed(link, a[1]);
    if (slot == 8)
        return link_current_file(link, a[1]);
    return ComNotImplemented;
}
