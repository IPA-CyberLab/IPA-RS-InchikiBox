// Windows 11 NOTIFYICONDATAA/W layout, both 64-bit guest ABIs.
// No host pointer or compiler-specific struct padding is used.
static unsigned tray_label(u8 *out, const u8 *input, int wide, unsigned units) {
    for (unsigned i = 0, j = 0; i < units; j++) {
        unsigned used = 1;
        u32 c = wide ? decode(input + 2 * i, 2) : decode_sjis(input + i, units - i, &used);
        if (!c)
            return 0;
        if (c > 0xffff)
            return 1113;
        encode(out + 2 * j, 2, c);
        i += used;
    }
    return 87;
}
static int tray_bitmap(u8 *out, u64 handle) {
    const PrivateIcon *icon = icon_by_id(handle);
    if (!icon)
        return error(BadIcon);
    if (!raster_cost(2 * TrayEdge * TrayEdge))
        return error(8);
    for (unsigned hot = 0; hot < 2; hot++)
        for (int y = 0; y < TrayEdge; y++) {
            unsigned row = sample_range(y, TrayEdge, icon->height, 0, 0).first * icon->width;
            for (int x = 0; x < TrayEdge; x++) {
                unsigned i = row + sample_range(x, TrayEdge, icon->width, 0, 0).first;
                u32 rgb = icon_pixel(icon, i, 3, hot ? TrayOver : TrayBase);
                *out++ = rgb >> 16;
                *out++ = rgb >> 8;
                *out++ = rgb;
            }
        }
    return 1;
}
static u32 tray_api(unsigned id, const u64 *a) {
    Message m = {.op = TrayRequest, .n = TrayHeader};
    if (id == ApiShell_NotifyIconGetRect) {
        if (!a[0] || !a[1] || load(a[0], 4) != 40)
            return ShellArgument;
        const u8 *key = access_at(a[0], 40, R);
        if (decode(key + 20, 8) || decode(key + 28, 8))
            return 0x80070032u;
        m.a = TrayRect;
        m.value = decode(key + 8, 8);
        m.b = decode(key + 16, 4);
        if (!rpc(&m))
            return 0x80070000u | (last_error & 65535u);
        if (m.n != 16)
            fail("tray rectangle response", m.n);
        memcpy(access_at(a[1], 16, W), m.data, 16);
        return 0;
    }
    unsigned command = a[0];
    int wide = id == ApiShell_NotifyIconW;
    unsigned size = wide ? 976 : 528;
    if (!a[1] || command > TrayVersion)
        return error(87);
    if (load(a[1], 4) != size)
        return error(50);
    const u8 *data = access_at(a[1], size, R);
    m.a = command;
    m.value = decode(data + 8, 8);
    m.b = decode(data + 16, 4);
    unsigned flags = decode(data + 20, 4);
    if (flags & 0x20)
        return error(50); // NIF_GUID
    if (command == TrayVersion)
        encode(m.data, 4, decode(data + (wide ? 816 : 432), 4));
    if (command == TrayAdd || command == TrayChange) {
        if (flags & ~TrayFields)
            return error(50);
        m.c = flags;
        if (flags & TrayMessage)
            encode(m.data, 4, decode(data + 24, 4));
        if (flags & TrayState)
            memcpy(m.data + 4, data + (wide ? 296 : 168), 8);
        if (flags & TrayTip) {
            unsigned status = tray_label(m.data + TrayHeader, data + 40, wide, TrayUnits);
            if (status)
                return error(status);
        }
        if (flags & TrayPicture) {
            if (!tray_bitmap(m.data + TrayTile, decode(data + 32, 8)))
                return 0;
        }
        m.n = tray_prefix(flags);
        if (flags & TrayInfo) {
            u8 *body = m.data + m.n;
            unsigned status = tray_label(body, data + (wide ? 304 : 176), wide, TrayInfoUnits);
            if (!status && decode(body, 2)) {
                status = tray_label(body + TrayInfoUnits * 2, data + (wide ? 820 : 436), wide,
                                    TrayTitleUnits);
                encode(m.data + 12, 4, decode(data + (wide ? 948 : 500), 4));
            }
            if (status)
                return error(status);
            m.n += TrayInfoBytes;
        }
    }
    return rpc(&m);
}
