#pragma once
#define GUEST_WINDOWS u"C:\\Windows"
#define GUEST_SYSTEM GUEST_WINDOWS u"\\System32"
#define GUEST_PROFILE u"C:\\Inchiki"
#define GUEST_APPDATA GUEST_PROFILE u"\\AppData\\Roaming"
#define GUEST_LOCALAPPDATA GUEST_PROFILE u"\\AppData\\Local"
#define GUEST_LOGIN u"Guest"
#define STATION_TEMPLATE u"IB-000000000000"
enum { StationLength = sizeof STATION_TEMPLATE / 2 - 1 };
_Static_assert(StationLength == 15, "NetBIOS label length");
// Stable across worker forks and reopens. Like the serial exposed through
// GetFileInformationByHandleEx this is public guest metadata, never a key.
static inline void station_name(u16 *out) {
    static const u16 hex[] = u"0123456789ABCDEF";
    memcpy(out, STATION_TEMPLATE, sizeof STATION_TEMPLATE);
    for (unsigned i = 0; i < 12; ++i)
        out[StationLength - 1 - i] = hex[volume_serial >> (4 * i) & 15];
}
