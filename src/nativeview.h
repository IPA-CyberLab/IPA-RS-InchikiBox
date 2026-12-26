// Anonymous section objects may also wrap a file already open in this
// session. No executable mapping, host address or foreign process handle
// is accepted. The broker independently checks rights on every map.
enum {
    NtNotMapped = 0xc0000019u,
    NtViewSize = 0xc000001fu,
    NtSectionTooBig = 0xc0000040u,
    NtSectionProtection = 0xc000004eu,
    NtEmptyFile = 0xc000011eu
};
static u32 native_create_section(const u64 *a) {
    if (!a[0])
        return NtFault;
    unsigned rights = a[1], protection = a[4];
    if ((u32)a[5] != 0x08000000 || (rights & ~0x000f0007u))
        return NtUnsupported;
    if (protection != 4 && protection != 2)
        return NtBadProtection;
    Message m = {
        .op = CreateSection, .value = a[6], .a = protection, .c = NtSectionRights | (rights & 6u)};
    u32 e = unnamed_attributes(&m, a[2]);
    if (e)
        return e;
    u64 maximum = a[3] ? load(a[3], 8) : 0;
    if (!maximum && !a[6])
        return NtBadParameter;
    if (maximum > ViewStep)
        return NtSectionTooBig;
    m.b = maximum;
    access_at(a[0], 8, W);
    u64 handle = rpc(&m);
    if (!handle)
        return m.error == 1006 ? NtEmptyFile : native_error(m.error);
    save(a[0], 8, handle);
    return 0;
}
static u32 native_view(unsigned id, const u64 *a) {
    if (id == ApiNtCreateSection)
        return native_create_section(a);
    if (id == ApiNtUnmapViewOfSection) {
        if (a[0] != ~0ul)
            return NtBadHandle;
        u64 off = a[1] - VIEW_BASE;
        if (off >= VIEW_SPAN || off % ViewStep >= mappings[off / ViewStep].length)
            return NtNotMapped;
        // The NT API accepts any address inside the view.
        u64 base = VIEW_BASE + (off / ViewStep) * ViewStep;
        return section_api(ApiUnmapViewOfFile, &base) ? 0 : NtNotMapped;
    }
    if (id != ApiNtMapViewOfSection)
        fail("unknown NT view API", id);
    if (a[1] != ~0ul)
        return NtBadHandle;
    if (!a[2] || !a[6])
        return NtFault;
    if (a[3] || a[4] || (a[5] && load(a[5], 8)) || (u32)a[7] != 2 || (u32)a[8])
        return NtUnsupported;
    u32 protection = a[9];
    if (protection != 2 && protection != 4)
        return NtBadProtection;
    u64 preferred = load(a[2], 8), length = load(a[6], 8);
    if (length > ViewStep)
        return NtViewSize;
    if (preferred && (preferred - VIEW_BASE >= VIEW_SPAN || preferred % ViewStep))
        return NtConflict;
    access_at(a[2], 8, W);
    access_at(a[6], 8, W);
    if (a[5])
        access_at(a[5], 8, W);
    Message m = {.op = MapSection,
                 .value = a[0],
                 .a = protection == 4 ? 2 : 4,
                 .b = (length + Page - 1) & ~(u64)(Page - 1)};
    u64 base = map_section(&m, preferred);
    if (!base) {
        if (m.c == MapSizeError)
            return NtViewSize;
        if (m.c == MapProtectionError)
            return NtSectionProtection;
        return m.error == 487 ? NtConflict : native_error(m.error);
    }
    save(a[2], 8, base);
    save(a[6], 8, m.a);
    if (a[5])
        save(a[5], 8, 0);
    return 0;
}
