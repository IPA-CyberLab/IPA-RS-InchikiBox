// Geometry belongs to the guest volume. The backing file, the host file
// system where it lives, and the host page size are never queried here.
_Static_assert(VolumeBytes % ClusterBytes == 0 && !(ClusterBytes & (ClusterBytes - 1)),
               "volume geometry");
static const u16 fs_name[] = u"InchikiFS";
enum {
    FsNameBytes = sizeof fs_name - 2,
    FsFlags = 2 | 4, // FILE_CASE_PRESERVED_NAMES | FILE_UNICODE_ON_DISK
    MaxComponent = NameUnits - 1
};
static int volume_query(Message *m) {
    m->op = VolumeInfo;
    if (!rpc(m))
        return 0;
    if (m->n != 16 || m->b != VolumeBytes || m->a > m->b)
        fail("volume information", m->n);
    return 1;
}
// A drive root is valid for geometry queries. This never makes the drive root
// addressable by a file operation outside the synthetic subtree.
static int drive_path(u64 address, int wide, int root_only, ResolvedPath *path) {
    if (!address)
        return 1;
    u8 bytes[520];
    unsigned size;
    if (!guest_text(&address, wide, bytes, sizeof bytes, &size))
        return 0;
    int drive = size >= 4 && decode(bytes + 2, 2) == ':';
    if (drive && disk_fold(decode(bytes, 2)) != disk_fold(volume_root[0]))
        return error(15);
    unsigned start = drive ? 4 : 0;
    if (size == start + 2 && (decode(bytes + start, 2) == '\\' || decode(bytes + start, 2) == '/'))
        return 1;
    if (root_only)
        return error(123);
    return resolve_counted(bytes, size, 0, path);
}
static void optional_number(u64 address, unsigned width, u64 value) {
    if (address)
        save(address, width, value);
}
static u32 disk_space(const u64 *a, int wide, int extended) {
    ResolvedPath path = {0};
    if (!drive_path(a[0], wide, 0, &path))
        return 0;
    Message m = {0};
    put_path(&m, &path.relative);
    if (!volume_query(&m))
        return error(extended && m.error == 2 ? 3 : m.error);
    unsigned available = m.b - m.a;
    if (extended) {
        optional_number(a[1], 8, available);
        optional_number(a[2], 8, m.b);
        optional_number(a[3], 8, available);
    } else {
        optional_number(a[1], 4, SectorsPerCluster);
        optional_number(a[2], 4, SectorBytes);
        optional_number(a[3], 4, available / ClusterBytes);
        optional_number(a[4], 4, m.b / ClusterBytes);
    }
    return 1;
}
static u32 volume_information(const u64 *a, int wide, int handle) {
    Message m = {.a = handle, .value = handle ? a[0] : 0};
    if (!handle && !drive_path(a[0], wide, 1, 0))
        return 0;
    if (!volume_query(&m))
        return 0;
    if ((a[1] && !(u32)a[2]) || (a[6] && (u32)a[7] <= FsNameBytes / 2))
        return error(24);
    if (a[1])
        save(a[1], wide ? 2 : 1, 0); // Unlabelled session volume.
    optional_number(a[3], 4, decode(m.data, 4));
    optional_number(a[4], 4, MaxComponent);
    optional_number(a[5], 4, FsFlags);
    if (a[6])
        text_result((const u8 *)fs_name, FsNameBytes, wide, a[6], a[7], 0);
    return 1;
}
static u64 volume_api(unsigned id, const u64 *a) {
    int wide = id != ApiGetDriveTypeA && id != ApiGetLogicalDriveStringsA &&
               id != ApiGetVolumePathNameA && id != ApiGetDiskFreeSpaceA &&
               id != ApiGetDiskFreeSpaceExA && id != ApiGetVolumeInformationA;
    switch (id) {
    case ApiGetVolumeInformationA:
    case ApiGetVolumeInformationW:
    case ApiGetVolumeInformationByHandleW:
        return volume_information(a, wide, id == ApiGetVolumeInformationByHandleW);
    case ApiGetDiskFreeSpaceA:
    case ApiGetDiskFreeSpaceW:
    case ApiGetDiskFreeSpaceExA:
    case ApiGetDiskFreeSpaceExW:
        return disk_space(a, wide, id == ApiGetDiskFreeSpaceExA || id == ApiGetDiskFreeSpaceExW);
    case ApiGetDriveTypeA:
    case ApiGetDriveTypeW:
        return drive_path(a[0], wide, 1, 0) ? 3 : 1; // DRIVE_FIXED / DRIVE_NO_ROOT_DIR
    case ApiGetLogicalDrives:
        return 1u << (volume_root[0] - 'A');
    case ApiGetLogicalDriveStringsW:
    case ApiGetLogicalDriveStringsA:
        if ((u32)a[0] < 5)
            return 5;
        if (!a[1])
            return error(87);
        text_result((const u8 *)volume_root, 6, wide, a[1], 4, 0);
        save(a[1] + (wide ? 8 : 4), wide ? 2 : 1, 0);
        return 4;
    case ApiGetVolumePathNameA:
    case ApiGetVolumePathNameW: {
        if (!a[1] || !a[0])
            return error(87);
        ResolvedPath path = {0};
        if (!drive_path(a[0], wide, 0, &path))
            return 0;
        if ((u32)a[2] < 3)
            return error(206);
        unsigned n = (u32)a[2] == 3 ? 2 : 3;
        text_result((const u8 *)volume_root, n * 2, wide, a[1], a[2], 0);
        // The W probes observe ERROR_MORE_DATA after resolving a subdirectory.
        last_error = 234;
        return 1;
    }
    default:
        fail("volume API", id);
    }
}
