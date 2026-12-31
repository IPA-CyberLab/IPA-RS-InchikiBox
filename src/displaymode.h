// One immutable virtual adapter and its primary monitor. The guest draws
// into 32-bit surfaces even if a viewer negotiates RGB565 or BGR24.
static void display_text(u8 *out, unsigned unit, const char *s) {
    for (unsigned i = 0;; ++i) {
        encode(out + i * unit, unit, s[i]);
        if (!s[i])
            return;
    }
}
static int enum_device(const u64 *a, unsigned unit) {
    if ((u32)a[3])
        return error(50); // No GUID_DEVINTERFACE_MONITOR registration.
    if (!a[2])
        return error(87);
    unsigned size = 8 + 416 * unit;
    if (load(a[2], 4) != size)
        return error(87);
    if ((u32)a[1] || (a[0] && !display_name(a[0], unit, adapter_name)))
        return 0;
    u8 *out = access_at(a[2], size, W);
    memset(out, 0, size);
    encode(out, 4, size);
    display_text(out + 4, unit, a[0] ? "\\\\.\\DISPLAY1\\Monitor0" : adapter_name);
    display_text(out + 4 + 32 * unit, unit,
                 a[0] ? "InchikiBox Virtual Monitor" : "InchikiBox Virtual Display");
    // ACTIVE on the monitor. ATTACHED_TO_DESKTOP and PRIMARY_DEVICE on the adapter.
    encode(out + 4 + 160 * unit, 4, a[0] ? 1 : 5);
    return 1;
}
static int enum_mode(const u64 *a, unsigned unit, int extended) {
    if (!a[2])
        return error(87);
    if (extended && ((u32)a[3] & ~6u))
        return error(50); // EDS_RAWMODE and EDS_ROTATEDMODE see the same one mode.
    // The non-Ex function writes only through dmDisplayFrequency,
    // even with a full DEVMODE. Ex accepts both public layouts.
    unsigned name = 32 * unit, base = 60 + 2 * name;
    unsigned capacity = load(a[2] + name + 4, 2);
    if (capacity != base && capacity != base + 32)
        return error(87);
    unsigned size = extended ? capacity : base;
    if (load(a[2] + name + 6, 2))
        return error(50); // No driver-private data.
    if (a[0] && !display_name(a[0], unit, adapter_name))
        return 0;
    u32 which = a[1];
    // Mode 0, ENUM_CURRENT_SETTINGS and ENUM_REGISTRY_SETTINGS. The
    // station's launch geometry is also its only configured default.
    if (which && which < 0xfffffffeu)
        return 0;
    u8 *out = access_at(a[2], size, W);
    memset(out, 0, size);
    display_text(out, unit, adapter_name);
    encode(out + name, 2, 0x401);
    encode(out + name + 2, 2, 1);
    encode(out + name + 4, 2, size);
    // The enumerable mode reports format, geometry, frequency, scan
    // flags and orientation. Current and saved also include position
    // and fixed output mode (default scaling).
    encode(out + name + 8, 4, which ? 0x207c00a0 : 0x007c0080);
    unsigned bits = 40 + 2 * name;
    encode(out + bits, 4, AdapterDepth);
    encode(out + bits + 4, 4, ScreenWidth);
    encode(out + bits + 8, 4, ScreenHeight);
    encode(out + bits + 16, 4, AdapterRefresh);
    return 1;
}
