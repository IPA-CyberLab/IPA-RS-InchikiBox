// One private desktop child identifier is a counted UTF-16 guest path.
// PIDLs are caller-owned data, never authority to access a file. Recheck
// names on input and ask the broker for every attribute observation.
enum {
    PidlMark = 0x31464249u,
    PidlHeader = 6,
    ShellFolderBit = 0x20000000,
    ShellFiles = 0x40000000,
    ShellAncestor = 0x10000000,
    ShellReadonly = 0x40000,
    ShellHidden = 0x80000
};
static u32 pidl_failure(u32 e) {
    return e ? 0x80070000u | (e & 65535) : ComFailed;
}
static int pidl_name(u64 p, Name *name) {
    if (!p)
        return 0;
    unsigned cb = load(p, 2);
    if (cb < PidlHeader + 2 || cb >= PidlHeader + 2 * NameUnits || (cb & 1))
        return 0;
    const u8 *data = access_at(p, cb + 2, R);
    return decode(data + 2, 4) == PidlMark && !decode(data + cb, 2) &&
           disk_name(name, data + PidlHeader, cb - PidlHeader, 0);
}
static u32 pidl_attributes(const Name *name, u32 *flags) {
    Message m = {.op = AttributesDisk};
    put_path(&m, name);
    u32 bits = rpc(&m);
    if (bits == 0xffffffffu)
        return pidl_failure(last_error);
    *flags = ShellFiles;
    if (bits & 16)
        *flags |= ShellFolderBit | ShellAncestor;
    if (bits & 1)
        *flags |= ShellReadonly;
    if (bits & 2)
        *flags |= ShellHidden;
    return 0;
}
static u32 desktop_parse(const u64 *a) {
    if (!a[3] || !a[5])
        return ComArgument;
    save(a[5], 8, 0);
    if (a[2])
        return ComNotImplemented; // No bind context or remote namespace
    if (a[4])
        access_at(a[4], 4, W);
    if (a[6])
        access_at(a[6], 4, W);
    u8 text[520];
    u64 p = a[3];
    unsigned bytes = 0;
    if (!guest_text(&p, 1, text, sizeof text, &bytes))
        return pidl_failure(last_error);
    if (bytes >= 4 && decode(text, 2) == '\\' && decode(text + 2, 2) == '\\')
        return ComNotImplemented;
    Name desktop = {u"Desktop"};
    ResolvedPath path;
    if (!resolve_from(text, bytes, 0, &desktop, &path))
        return pidl_failure(last_error);
    if (!path.relative.ch[0])
        return ComNotImplemented;
    u32 flags = 0, status = pidl_attributes(&path.relative, &flags);
    if (status)
        return status;
    if (path.trailing && !(flags & ShellFolderBit))
        return pidl_failure(267);
    unsigned n = units(&path.relative) * 2, cb = PidlHeader + n;
    u64 id = task_alloc(cb + 2);
    if (!id)
        return ComNoMemory;
    u8 *out = access_at(id, cb + 2, W);
    encode(out, 2, cb);
    encode(out + 2, 4, PidlMark);
    memcpy(out + PidlHeader, path.relative.ch, n);
    encode(out + cb, 2, 0);
    if (a[4])
        save(a[4], 4, bytes / 2);
    if (a[6])
        save(a[6], 4, load(a[6], 4) & flags);
    save(a[5], 8, id);
    return 0;
}
static u32 desktop_name(const u64 *a) {
    unsigned how = (u32)a[2];
    if (how & ~0x8001u)
        return ComNotImplemented;
    Name name = {0};
    if (!a[3] || !pidl_name(a[1], &name))
        return ComArgument;
    // STRRET_WSTR: the caller owns a separate task-memory string.
    access_at(a[3], 16, W);
    u8 text[2 * PathUnits];
    unsigned length;
    if (how == 0x8000)
        length = full_path(&name, 0, text);
    else {
        unsigned n = units(&name), start = n;
        while (start && name.ch[start - 1] != '\\')
            start--;
        length = n - start;
        memcpy(text, name.ch + start, 2 * length);
    }
    u64 p = task_alloc(2 * length + 2);
    if (!p)
        return ComNoMemory;
    memcpy(access_at(p, 2 * length, W), text, 2 * length);
    save(p + 2 * length, 2, 0);
    save(a[3], 4, 0);
    save(a[3] + 8, 8, p);
    return 0;
}
static u32 desktop_attributes(const u64 *a) {
    u32 count = (u32)a[1];
    if (count > 64 || !a[3] || (count && !a[2]))
        return ComArgument;
    u32 bits = load(a[3], 4);
    if (count)
        access_at(a[2], 8 * count, R);
    else
        bits &= ShellFolderBit | ShellAncestor | ShellFiles;
    for (unsigned i = 0; i < count; i++) {
        Name name = {0};
        if (!pidl_name(load(a[2] + i * 8, 8), &name))
            return ComArgument;
        u32 flags, status = pidl_attributes(&name, &flags);
        if (status)
            return status;
        bits &= flags;
    }
    save(a[3], 4, bits);
    return 0;
}
static u32 desktop_compare(const u64 *a) {
    if (a[1] & ~0x10000000ul)
        return ComNotImplemented;
    Name x = {0}, y = {0};
    if (!pidl_name(a[2], &x) || !pidl_name(a[3], &y))
        return ComArgument;
    for (unsigned i = 0; i < NameUnits; i++) {
        unsigned c = disk_fold(x.ch[i]), d = disk_fold(y.ch[i]);
        if (c != d)
            return c < d ? 0xffff : 1;
        if (!c)
            return 0;
    }
    return ComArgument;
}
static u32 desktop_method(unsigned slot, const u64 *a) {
    switch (slot) {
    case 3:
        return desktop_parse(a);
    case 7:
        return desktop_compare(a);
    case 9:
        return desktop_attributes(a);
    case 11:
        return desktop_name(a);
    default:
        return ComNotImplemented;
    }
}
static u32 shell_object_api(unsigned api, const u64 *a) {
    if (api == ApiSHGetDesktopFolder)
        return com_offer(DesktopKind, 0, a[0]);
    if (api == ApiSHGetPathFromIDListW) {
        Name name = {0};
        if (!a[1] || !pidl_name(a[0], &name))
            return error(87);
        u8 text[2 * PathUnits];
        unsigned n = full_path(&name, 0, text);
        encode(text + 2 * n, 2, 0);
        memcpy(access_at(a[1], 2 * n + 2, W), text, 2 * n + 2);
        return 1;
    }
    return ComNotImplemented;
}
