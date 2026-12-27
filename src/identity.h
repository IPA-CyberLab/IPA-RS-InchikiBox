#include "guestnames.h"
// Directory APIs count the terminator only when reporting insufficient space.
// No Linux path or environment variable participates in module lookup.
static u64 identity_api(unsigned id, const u64 *a) {
    int wide = id == ApiGetWindowsDirectoryW || id == ApiGetSystemWindowsDirectoryW ||
               id == ApiGetSystemDirectoryW || id == ApiGetComputerNameW ||
               id == ApiGetComputerNameExW || id == ApiGetUserNameW;
    switch (id) {
    case ApiGetWindowsDirectoryA:
    case ApiGetWindowsDirectoryW:
    case ApiGetSystemWindowsDirectoryA:
    case ApiGetSystemWindowsDirectoryW:
        return text_result((const u8 *)GUEST_WINDOWS, sizeof GUEST_WINDOWS - 2, wide, a[0],
                           (u32)a[1], 0);
    case ApiGetSystemDirectoryA:
    case ApiGetSystemDirectoryW:
        return text_result((const u8 *)GUEST_SYSTEM, sizeof GUEST_SYSTEM - 2, wide, a[0], (u32)a[1],
                           0);
    case ApiGetComputerNameExA:
    case ApiGetComputerNameExW:
    case ApiGetComputerNameA:
    case ApiGetComputerNameW:
    case ApiGetUserNameA:
    case ApiGetUserNameW:
        break;
    default:
        fail("identity API", id);
    }
    int extended = id == ApiGetComputerNameExA || id == ApiGetComputerNameExW;
    int user = id == ApiGetUserNameA || id == ApiGetUserNameW;
    u32 format = extended ? (u32)a[0] : 0;
    u64 output = a[extended], size = a[extended + 1];
    if (!size || format >= 8)
        return error(87);
    u32 capacity = load(size, 4);
    access_at(size, 4, W);
    if (!output && capacity)
        return error(87);
    // A standalone, non-clustered workstation has no DNS suffix. The
    // physical and logical names are identical. All labels are ASCII.
    u16 station[StationLength + 1];
    station_name(station);
    const u16 *name = user ? GUEST_LOGIN : station;
    unsigned length = user ? sizeof GUEST_LOGIN / 2 - 1 : (format & 3) == 2 ? 0 : StationLength;
    if (capacity <= length) {
        save(size, 4, length + 1);
        return error(user ? 122 : extended ? 234 : 111);
    }
    text_result((const u8 *)name, length * 2, wide, output, capacity, 0);
    // On the observed non-clustered workstation a successful NetBIOS
    // lookup leaves ERROR_ENVVAR_NOT_FOUND. Do not set it on the Ex APIs.
    if (!user && !extended)
        last_error = 203;
    save(size, 4, length + user);
    return 1;
}
