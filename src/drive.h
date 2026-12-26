#include "finalpath.h"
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
// A drive root is valid for geometry queries. This never makes the drive root
// addressable by a file operation outside the synthetic subtree.
typedef struct {
    ResolvedPath path;
    unsigned root, drive_only, empty;
    u16 letter;
} DriveRef;
static int drive_path(u64 address, int wide, DriveRef *drive) {
    *drive = (DriveRef){.letter = volume_root[0], .root = 1};
    if (!address)
        return 1;
    u16 text[260];
    unsigned size;
    if (!guest_text(&address, wide, (u8 *)text, sizeof text, &size))
        return 0;
    unsigned n = size / 2;
    if (!n) {
        drive->empty = 1;
        return error(123);
    }
    unsigned start = 0;
    if (n >= 2 && text[1] == ':') {
        if (disk_fold(text[0]) != disk_fold(volume_root[0]))
            return error(15);
        drive->letter = text[0];
        drive->drive_only = n == 2;
        start = 2;
    }
    if (n == start + 1 && (text[start] == '\\' || text[start] == '/'))
        return 1;
    if (n == GuidUnits && mount_prefix(text, n, guid_template, 4) &&
        mount_prefix(text, n, session_guid(), GuidUnits)) {
        drive->path.form = ExtendedGuid;
        return 1;
    }
    drive->root = 0;
    return resolve_counted((const u8 *)text, size, 0, &drive->path);
}
static int drive_type(u64 address, int wide) {
    DriveRef drive;
    u32 previous = last_error;
    int parsed = drive_path(address, wide, &drive);
    if (parsed && (drive.root || drive.drive_only))
        return 3;
    if (parsed && drive.path.trailing) {
        Message m = {0};
        put_path(&m, &drive.path.relative);
        if (volume_query(&m)) {
            last_error = 4390; // ERROR_NOT_A_REPARSE_POINT
            return 3;
        }
    }
    last_error = previous;
    return 1; // DRIVE_NO_ROOT_DIR
}
static u32 volume_path(const u64 *a, int wide) {
    u32 capacity = a[2];
    if (!a[1] || !a[0] || !capacity)
        return error(87);
    DriveRef drive;
    if (!drive_path(a[0], wide, &drive)) {
        if (wide)
            save(a[1], 2, 0);
        return 0;
    }
    const u16 letters[] = {drive.letter, ':', '\\'};
    int guid = drive.path.form == ExtendedGuid;
    unsigned n = guid ? GuidUnits : 3;
    if (capacity < n) {
        if (wide)
            save(a[1], 2, 0);
        return error(206);
    }
    const u16 *p = guid ? session_guid() : letters;
    text_result((const u8 *)p, 2 * (n - (capacity == n)), wide, a[1], capacity, 0);
    last_error = 234;
    return 1;
}
static void optional_number(u64 address, unsigned width, u64 value) {
    if (address)
        save(address, width, value);
}
static u32 disk_space(const u64 *a, int wide, int extended) {
    DriveRef drive;
    if (!drive_path(a[0], wide, &drive))
        return 0;
    Message m = {0};
    put_path(&m, &drive.path.relative);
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
    if (!handle) {
        DriveRef drive;
        if (!drive_path(a[0], wide, &drive))
            return error(drive.empty ? 3 : last_error);
        if (!drive.root) {
            if (!drive.path.trailing)
                return error(123);
            put_path(&m, &drive.path.relative);
            if (!volume_query(&m))
                return 0;
            return error(144); // ERROR_DIR_NOT_ROOT
        }
    }
    if (!volume_query(&m))
        return 0;
    if ((a[1] && !(u32)a[2]) || (a[6] && !(u32)a[7]))
        return error(234);
    // The Unicode entry point writes the label before the file system
    // name. ANSI conversion of both strings waits for a complete reply.
    optional_number(a[3], 4, decode(m.data, 4));
    if (wide && a[1])
        save(a[1], 2, 0);
    if (a[6] && (u32)a[7] <= FsNameBytes / 2)
        return error(24);
    if (!wide && a[1])
        save(a[1], 1, 0);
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
    case ApiGetFinalPathNameByHandleW:
    case ApiGetFinalPathNameByHandleA:
        return final_path(a, id == ApiGetFinalPathNameByHandleW);
    case ApiQueryDosDeviceW:
        return dos_device(a);
    case ApiGetVolumePathNamesForVolumeNameW:
    case ApiGetVolumeNameForVolumeMountPointW:
        return mount_name(a, id == ApiGetVolumePathNamesForVolumeNameW);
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
        return drive_type(a[0], wide);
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
    case ApiGetVolumePathNameW:
        return volume_path(a, wide);
    default:
        fail("volume API", id);
    }
}
