// CFGMGR32 returns CONFIGRET, independent of the Win32 last-error slot.
// A snapshot contains no guest pointer, host device or physical machine ID.
enum { CmPointer = 3, CmFlags = 4, CmSmall = 26, CmBadId = 30 };
static int interface_snapshot(ComGuid *id) {
    if (!pnp_mode)
        return 0;
    Message m = {.op = QueryInterfaceClass, .n = sizeof id->data};
    if (!rpc(&m) || m.n != sizeof id->data)
        fail("PnP class query", m.n);
    memcpy(id->data, m.data, m.n);
    return 1;
}
static int instance_filter(u64 address, unsigned stride) {
    if (!address || !load(address, stride))
        return 1;
    for (unsigned i = 0; i < sizeof pnp_instance / 2; ++i) {
        u32 ch = load(address + stride * i, stride);
        if (fold_ascii_name(ch) != fold_ascii_name(pnp_instance[i]))
            return 0;
    }
    return 1;
}
static u32 config_manager(unsigned id, const u64 *a) {
    int size =
        id == ApiCM_Get_Device_Interface_List_SizeW || id == ApiCM_Get_Device_Interface_List_SizeA;
    unsigned stride =
        id == ApiCM_Get_Device_Interface_List_SizeW || id == ApiCM_Get_Device_Interface_ListW ? 2
                                                                                              : 1;
    u64 out = size ? a[0] : a[2];
    if (!out || !a[size])
        return CmPointer;
    if ((u32)a[size ? 3 : 4] & ~1u)
        return CmFlags;
    ComGuid query, found;
    memcpy(query.data, access_at(a[size], sizeof query.data, R), sizeof query.data);
    int present = instance_filter(a[1 + size], stride) && interface_snapshot(&found) &&
                  interface_equal(&query, &found);
    // One final list terminator in addition to the string's own terminator.
    unsigned count = present ? PnpUnits + 2 : 1;
    if (size)
        save(out, 4, count);
    else {
        if ((u32)a[3] < count)
            return CmSmall;
        u16 text[PnpUnits + 2] = {0};
        if (present)
            pnp_name(&found, 0, text);
        u8 *buf = access_at(out, stride * count, W);
        for (unsigned j = 0; j < count; ++j)
            encode(buf + j * stride, stride, text[j]);
    }
    return 0;
}
