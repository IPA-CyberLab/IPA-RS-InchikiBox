#pragma once
#include "guestnames.h"
// Recognize only the session's exact NetBIOS label. Unknown machines,
// named pipes, devices and extended DOS paths keep their earlier handling.
static int local_unc(const u8 *p, unsigned bytes) {
    if (bytes < 2 * (StationLength + 4) || (bytes & 1) || decode(p, 4) != 0x005c005cu ||
        decode(p + 4 + StationLength * 2, 2) != '\\')
        return 0;
    u16 host[StationLength + 1];
    station_name(host);
    for (unsigned i = 0; i < StationLength; i++)
        if (disk_fold(decode(p + 4 + 2 * i, 2)) != disk_fold(host[i]))
            return 0;
    return 1;
}
