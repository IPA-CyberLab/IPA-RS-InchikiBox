// The on-disk station ID is the guest's own public computer name.
// There is no domain join or network-backed directory in this profile.
static const u16 station_workgroup[] = u"WORKGROUP";
static u32 net_join(const u64 *a) {
    if (!a[1] || !a[2] || security_overlap(a[1], 8, a[2], 4))
        return 87;
    access_at(a[2], 4, W);
    if (!sid_allocate(station_workgroup, sizeof station_workgroup, a[1], NetApiAllocation))
        return last_error;
    save(a[2], 4, 2); // NetSetupWorkgroupName
    return 0;
}
static u32 net_workstation(const u64 *a) {
    unsigned level = (u32)a[1];
    if (level < 100 || level > 102)
        return NetLevel;
    if (level == 102)
        return 5; // guest does not have local administrator privileges
    u16 host[StationLength + 1];
    station_name(host);
    NetDraft d = {.used = level == 100 ? 32 : 40};
    encode(d.bytes, 4, 500); // PLATFORM_ID_NT
    encode(d.bytes + 24, 4, TargetMajor);
    encode(d.bytes + 28, 4, TargetMinor);
    if (!net_string(&d, 8, host) || !net_string(&d, 16, station_workgroup) ||
        (level == 101 && !net_string(&d, 32, u"")))
        return 8;
    return net_emit(&d, a[2]);
}
static int conflicting_dc_flags(u32 flags, u32 mask) {
    unsigned bits = flags & mask;
    return bits && (bits & (bits - 1));
}
// MS-NRPC DsrGetDcNameEx2. Check constraints before consulting the
// session's workgroup, including for requests with no explicit domain.
static u32 dc_flags(u32 flags, int site) {
    if ((flags & 0x3800000e) || conflicting_dc_flags(flags, 0x4c0) || // GC, PDC, KDC
        conflicting_dc_flags(flags, 0x30000) ||                       // input name format
        conflicting_dc_flags(flags, 0xc0000000) ||                    // result name format
        conflicting_dc_flags(flags, 0x06e80010) ||                    // required AD level
        ((flags & 0x2000) && (flags & 0x4f0)) || (site && (flags & 0x40000)))
        return 1004;
    return 0;
}
static u32 dc_domain(u64 ptr, u32 flags) {
    if (!ptr)
        return 0;
    u16 input[256];
    unsigned bytes;
    if (!guest_text(&ptr, 1, (u8 *)input, sizeof input, &bytes))
        return last_error;
    unsigned n = bytes / 2;
    if (!n)
        return 0;
    unsigned size = 0, dots = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned c = fold_ascii_name(input[i]);
        if (c > 127)
            return 50;
        if (c == '.') {
            if (!size || input[i - 1] == '-')
                return 1212;
            size = 0;
            dots++;
            continue;
        }
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') ||
            (!size && c == '-') || ++size > 63)
            return 1212;
    }
    if (!size || input[n - 1] == '-' || ((flags & 0x10000) && (dots || n > 15)) ||
        ((flags & 0x20000) && !dots))
        return 1212;
    return 0;
}
static u32 net_controller(const u64 *a) {
    if (!a[5])
        return 87;
    access_at(a[5], 8, W);
    u32 flags = a[4];
    u32 status = dc_flags(flags, !!a[3]);
    if (status)
        return status;
    status = dc_domain(a[1], flags);
    if (status)
        return status;
    if (a[2])
        access_at(a[2], 16, R);
    if (a[3]) {
        u16 site[256];
        u64 p = a[3];
        unsigned n;
        if (!guest_text(&p, 1, (u8 *)site, sizeof site, &n))
            return last_error;
    }
    // A standalone workstation has no trusted domain, cached locator
    // record or DC endpoint. Never ask the host resolver or emit a probe.
    return 1355;
}
