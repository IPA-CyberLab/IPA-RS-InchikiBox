// Classify ordinary Windows executables. This metadata check never grants
// permission to run a file. The PE loader independently validates any image
// selected by the operator. No guest bytes are parsed inside the broker.
enum { Binary32 = 0, Binary64 = 6, BadExe = 193, BinarySections = 96 };
_Static_assert(40 * BinarySections <= FileBytes, "section table fits one reply");

static u32 binary_read(Message *m, u64 handle, u32 offset, unsigned bytes) {
    *m = (Message){.op = ReadAtDisk, .value = handle, .a = offset, .c = 1, .n = bytes};
    if (!rpc(m))
        return last_error;
    return m->n == bytes ? 0 : BadExe;
}
static u32 classify_file(u64 handle, u32 *kind) {
    Message m = {.op = SizeDisk, .value = handle};
    if (!rpc(&m))
        return last_error;
    if (m.b || m.a < 64)
        return BadExe;
    u32 length = m.a;
    u32 status = binary_read(&m, handle, 0, 64);
    if (status)
        return status;
    if (decode(m.data, 2) != 0x5a4d)
        return BadExe;
    u32 offset = decode(m.data + 60, 4);
    if (offset < 64 || offset > length - 24)
        return BadExe;
    status = binary_read(&m, handle, offset, 24);
    if (status)
        return status;
    unsigned machine = decode(m.data + 4, 2), count = decode(m.data + 6, 2);
    unsigned optional = decode(m.data + 20, 2), flags = decode(m.data + 22, 2);
    if (decode(m.data, 4) != 0x4550 || (flags & 0x2002) != 2 || !count || count > BinarySections ||
        optional > length - offset - 24)
        return BadExe;
    int plus = machine == 0x8664 || machine == 0xaa64;
    if (!plus && machine != 0x14c)
        return 50;
    if (optional != (plus ? 240u : 224u))
        return BadExe;
    offset += 24;
    status = binary_read(&m, handle, offset, optional);
    if (status)
        return status;
    u32 image = decode(m.data + 56, 4), headers = decode(m.data + 60, 4);
    unsigned subsystem = decode(m.data + 68, 2);
    offset += optional;
    if (decode(m.data, 2) != (plus ? 0x20bu : 0x10bu) || headers > length || image < headers ||
        offset > headers || count * 40 > headers - offset)
        return BadExe;
    if (subsystem != 2 && subsystem != 3)
        return 50;
    status = binary_read(&m, handle, offset, count * 40);
    if (status)
        return status;
    for (unsigned i = 0; i < count; i++) {
        const u8 *s = m.data + i * 40;
        u32 memory = decode(s + 8, 4), address = decode(s + 12, 4);
        u32 bytes = decode(s + 16, 4), raw = decode(s + 20, 4);
        if (address < headers || address >= image || memory > image - address ||
            (bytes && (raw < headers || raw > length || bytes > length - raw)))
            return BadExe;
    }
    *kind = plus ? Binary64 : Binary32;
    return 0;
}

static int binary_type(u64 name, u64 out, int wide) {
    if (!name || !out)
        return error(87);
    access_at(out, 4, W);
    u8 text[2 * ImageUnits];
    unsigned bytes;
    if (!guest_text(&name, wide, text, sizeof text, &bytes))
        return 0;
    // Loader-provided absolute names can describe an executable or DLL
    // which has no second copy on the writable volume.
    for (unsigned i = 0; i < loaded_count; i++) {
        unsigned index = loaded[i];
        GuestImage scratch;
        const GuestImage *entry = module_path(index, &scratch);
        if (!env_order(text, bytes, (const u8 *)entry->path, entry->length * 2)) {
            if (index)
                return error(BadExe);
            // Read the validated machine, not mutable mapped headers.
            if (exe.machine != 0x8664 && exe.machine != 0xaa64)
                return error(50);
            save(out, 4, Binary64);
            return 1;
        }
    }
    ResolvedPath path;
    if (!resolve_counted(text, bytes, 0, &path))
        return 0;
    if (!path.relative.ch[0] || path.trailing)
        return error(5);
    Message m = {.op = OpenDisk, .a = disk_access(0x80000000), .b = 1, .c = 3};
    put_path(&m, &path.relative);
    u64 handle = rpc(&m);
    if (handle == ~0ul)
        return 0;
    u32 kind;
    u32 status = classify_file(handle, &kind);
    m = (Message){.op = CloseObject, .value = handle};
    if (!rpc(&m))
        return 0;
    if (status)
        return error(status);
    save(out, 4, kind);
    return 1;
}
