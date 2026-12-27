static int volume_query(Message *m) {
    m->op = VolumeInfo;
    if (!rpc(m))
        return 0;
    if (m->n != 16 || m->b != volume_capacity || m->a > m->b)
        fail("volume information", m->n);
    return 1;
}
// One mount for the session. Its persistent serial fills the variable
// fields of a private GUID. Never use this name as a permission check.
static const u16 device_root[] = u"\\Device\\InchikiVolume1";
static const u16 guid_template[] = u"\\\\?\\Volume{494e4348-0000-8000-8000-000000000000}\\";
enum { GuidUnits = sizeof guid_template / 2 - 1, DeviceUnits = sizeof device_root / 2 - 1 };
_Static_assert(GuidUnits == 49, "volume GUID length");
static void volume_guid(u16 *name, u64 serial) {
    memcpy(name, guid_template, sizeof guid_template);
    for (unsigned i = 0; i < 16; i++) {
        name[i < 12 ? 46 - i : 35 - i] = "0123456789abcdef"[serial & 15];
        serial >>= 4;
    }
}
static const u16 *session_guid(void) {
    static u16 path[GuidUnits + 1];
    if (!path[0]) {
        Message m = {0};
        if (!volume_query(&m))
            fail("no virtual volume", m.error);
        volume_guid(path, decode(m.data, 8));
    }
    return path;
}
static int mount_prefix(const u16 *p, unsigned len, const u16 *prefix, unsigned n) {
    if (len < n)
        return 0;
    for (unsigned i = 0; i < n; i++)
        if (disk_fold(p[i]) != disk_fold(prefix[i]))
            return 0;
    return 1;
}
enum { DosPath, ExtendedDos, ExtendedGuid };
