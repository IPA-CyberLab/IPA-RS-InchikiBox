static u32 image_name(unsigned id, const u64 *a) {
    int query = id == ApiQueryFullProcessImageNameW || id == ApiQueryFullProcessImageNameA;
    int wide = id == ApiQueryFullProcessImageNameW || id == ApiK32GetProcessImageFileNameW;
    unsigned native = query ? (u32)a[1] : 1;
    if (native > 1 || (query && !a[3]))
        return error(87);
    const GuestImage *image = process_image_path(a[0], !native);
    if (!image)
        return 0;
    u64 buffer = a[1 + query];
    u32 capacity = query ? load(a[3], 4) : (u32)a[2];
    if (query)
        access_at(a[3], 4, W);
    u16 path[DeviceUnits + ImageUnits];
    unsigned units = image->length;
    const u16 *name = image->path;
    if (native) {
        if (units < 3 || name[0] != 'C' || name[1] != ':' || name[2] != '\\')
            return error(15);
        memcpy(path, device_root, 2 * DeviceUnits);
        memcpy(path + DeviceUnits, name + 2, 2 * (units - 2));
        name = path;
        units += DeviceUnits - 2;
    }
    unsigned length = wide ? units : ansi_bytes((const u8 *)name, 2 * units, 0);
    if (length >= capacity)
        return error(122);
    if (!buffer)
        return error(87);
    if (!text_result((const u8 *)name, 2 * units, wide, buffer, capacity, 0))
        return 0;
    if (!query)
        return length;
    save(a[3], 4, length);
    return 1;
}
static u32 process_handle_count(const u64 *a) {
    if (!a[1])
        return error(87);
    access_at(a[1], 4, W);
    Message m = {.op = ProcessInfo, .a = QueryProcessHandles, .value = a[0]};
    if (!rpc(&m))
        return 0;
    unsigned total = m.b;
    if (m.c) {
        for (unsigned i = 0; i < 3; i++)
            total += streams[i].open;
        for (unsigned i = 1; i < thread_count; i++)
            total += threads[i].open;
        for (unsigned i = 0; i < OpenCount; i++)
            total += thread_copies[i].slot != 0;
        for (unsigned i = 0; i < SearchLimit; i++)
            total += searches[i].handle != 0;
    }
    save(a[1], 4, total);
    return 1;
}
