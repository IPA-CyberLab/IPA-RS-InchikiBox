// The broker supplies a counted path relative to the private root, starting
// with one backslash. NT file name queries include the mount subdirectory.
static unsigned relative_name(const Message *m, u8 *out) {
    if (m->n < DetailsName + 2 || m->n > DetailsName + 2 * NameUnits || (m->n & 1) ||
        decode(m->data + DetailsName, 2) != '\\')
        fail("file name length", m->n);
    unsigned n = 2 * (RootLength - 2), tail = m->n - DetailsName;
    memcpy(out, volume_root + 2, n);
    if (tail == 2)
        return n;
    memcpy(out + n, m->data + DetailsName, tail);
    return n + tail;
}
static u32 final_path(const u64 *a, int wide) {
    // No hard links, junctions or short aliases. Both FILE_NAME_OPENED
    // and FILE_NAME_NORMALIZED use the current stored spelling here.
    u32 flags = a[3], kind = flags & 7;
    if (kind & (kind - 1))
        return error(87);
    Message m = {.op = FileDetails, .value = a[0]};
    if (!rpc(&m))
        return 0;
    u16 name[GuidUnits + PathUnits];
    unsigned prefix = 0;
    if (!kind) {
        memcpy(name, guid_template, 8);
        memcpy(name + 4, volume_root, 4);
        prefix = 6;
    } else if (kind == 1) {
        volume_guid(name, decode(m.data + 48, 8));
        prefix = GuidUnits - 1;
    } else if (kind == 2) {
        memcpy(name, device_root, sizeof device_root - 2);
        prefix = DeviceUnits;
    }
    unsigned n = relative_name(&m, (u8 *)(name + prefix));
    unsigned bytes = 2 * prefix + n;
    if (kind <= 1)
        last_error = 0;
    if (wide && (u32)a[2] <= bytes / 2) {
        last_error = 8;
        return bytes / 2 + 1;
    }
    // ANSI returns the encoded size without the NUL even on a sizing
    // call, but only writes when the NUL fits as well.
    u32 result = text_result((const u8 *)name, bytes, wide, a[1], a[2], 0);
    return !wide && result > (u32)a[2] ? result - 1 : result;
}
static u32 dos_device(const u64 *a) {
    u16 list[GuidUnits + 4] = {0};
    unsigned n;
    if (a[0]) {
        u16 name[260];
        unsigned bytes;
        u64 p = a[0];
        if (!guest_text(&p, 1, (u8 *)name, sizeof name, &bytes))
            return 0;
        if (bytes && name[bytes / 2 - 1] == '\\')
            return error(6);
        if (!(bytes == 4 && mount_prefix(name, 2, volume_root, 2)) &&
            !(bytes == 2 * (GuidUnits - 5) &&
              mount_prefix(name, bytes / 2, session_guid() + 4, GuidUnits - 5)))
            return error(2);
        memcpy(list, device_root, sizeof device_root);
        n = DeviceUnits + 2;
    } else {
        // The drive and its volume GUID are the only DOS aliases here.
        memcpy(list, volume_root, 4);
        memcpy(list + 3, session_guid() + 4, 2 * (GuidUnits - 5));
        n = GuidUnits;
    }
    if ((u32)a[2] < n) {
        if (a[0] && a[1] && (u32)a[2] == n - 1)
            memcpy(access_at(a[1], (n - 1) * 2, W), list, (n - 1) * 2);
        return error(122);
    }
    if (!a[1])
        return error(87);
    memcpy(access_at(a[1], n * 2, W), list, 2 * n);
    return n;
}
static u32 mount_name(const u64 *a, int paths) {
    u16 name[260];
    unsigned bytes;
    u64 p = a[0];
    if (!guest_text(&p, 1, (u8 *)name, sizeof name, &bytes))
        return 0;
    unsigned n = bytes / 2;
    const u16 *guid = session_guid();
    int match = n == GuidUnits && mount_prefix(name, n, guid, GuidUnits);
    if (paths) {
        if (!a[3])
            return error(87);
        if (!match)
            return error(n && name[n - 1] == '\\' ? 87 : 123);
        u16 list[5] = {volume_root[0], ':', '\\', 0, 0};
        unsigned copied = (u32)a[2] < 5 ? (u32)a[2] : 5;
        if (copied && !a[1])
            return error(87);
        if (copied)
            memcpy(access_at(a[1], 2 * copied, W), list, copied * 2);
        save(a[3], 4, 5);
        last_error = 234;
        return copied == 5;
    }
    if (!a[1] || !(u32)a[2])
        return error(87);
    save(a[1], 2, 0);
    if (!n || name[n - 1] != '\\')
        return error(123);
    if (!match && n != 1 && !(n == 3 && mount_prefix(name, n, volume_root, 3))) {
        ResolvedPath path;
        if (!resolve_counted((const u8 *)name, bytes, 0, &path))
            return 0;
        Message m = {0};
        put_path(&m, &path.relative);
        if (!volume_query(&m))
            return 0;
        return error(4390); // Existing directory without a mount point.
    }
    if ((u32)a[2] < GuidUnits + 1)
        return error(206);
    memcpy(access_at(a[1], sizeof guid_template, W), guid, sizeof guid_template);
    last_error = 234;
    return 1;
}
