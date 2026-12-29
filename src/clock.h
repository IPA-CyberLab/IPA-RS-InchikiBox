#include "processor.h"
// All monotonic clocks within this virtual session use a common epoch.
static u64 uptime_ns(void) {
    Message now = {.op = Timestamp};
    return rpc(&now) - session_start;
}
static u64 performance_ticks(void) {
    return uptime_ns() / (1000000000u / GuestFrequency);
}
#include "civil.h"
static u64 wall_ticks(int local) {
    Message now = {.op = FileTimeNow};
    u64 utc = rpc(&now);
    if (utc >= (1ul << 63) - JST_OFFSET)
        fail("system clock out of range", utc);
    return utc + (local ? JST_OFFSET : 0);
}
#include "timezones.h"
static u64 clock_api(unsigned id, const u64 *a) {
    u64 destination = a[0];
    if (id == ApiQueryInterruptTime || id == ApiQueryInterruptTimePrecise) {
        save(destination, 8, uptime_ns() / 100);
        return 0;
    }
    if (id == ApiGetTickCount || id == ApiGetTickCount64) {
        u64 elapsed = uptime_ns() / 1000000;
        return id == ApiGetTickCount ? (u32)elapsed : elapsed;
    }
    if (id == ApiQueryPerformanceCounter || id == ApiQueryPerformanceFrequency ||
        id == ApiRtlQueryPerformanceCounter || id == ApiRtlQueryPerformanceFrequency) {
        int frequency = id == ApiQueryPerformanceFrequency || id == ApiRtlQueryPerformanceFrequency;
        save(destination, 8, frequency ? GuestFrequency : performance_ticks());
        return 1;
    }
    if (id == ApiGetSystemTimeAsFileTime || id == ApiGetSystemTimePreciseAsFileTime) {
        save(destination, 8, wall_ticks(0));
        return 0;
    }
    if (id == ApiGetSystemTime || id == ApiGetLocalTime) {
        write_civil(destination, civil_time(wall_ticks(id == ApiGetLocalTime)));
        return 0;
    }
    if (id == ApiGetTimeZoneInformation || id == ApiGetDynamicTimeZoneInformation ||
        id == ApiGetTimeZoneInformationForYear)
        return zone_query(id, a);
    if (id == ApiSystemTimeToTzSpecificLocalTime || id == ApiTzSpecificLocalTimeToSystemTime ||
        id == ApiSystemTimeToTzSpecificLocalTimeEx || id == ApiTzSpecificLocalTimeToSystemTimeEx)
        return translate_zone(id, a);
    if (id == ApiSystemTimeToFileTime) {
        Civil d = read_civil(a[0]);
        if (!valid_date(d) || !valid_time(d))
            return error(87);
        save(a[1], 8, file_ticks(d));
        return 1;
    }
    u64 ticks = load(a[0], 8);
    if (id == ApiCompareFileTime) {
        u64 other = load(a[1], 8);
        return (u32)((ticks > other) - (ticks < other));
    }
    if (ticks >> 63)
        return error(87);
    if (id == ApiFileTimeToSystemTime) {
        write_civil(a[1], civil_time(ticks));
        return 1;
    }
    if (id == ApiFileTimeToLocalFileTime || id == ApiLocalFileTimeToFileTime) {
        ticks += id == ApiFileTimeToLocalFileTime ? JST_OFFSET : -JST_OFFSET;
        if (ticks >> 63)
            return error(87);
        save(a[1], 8, ticks);
        return 1;
    }
    fail("clock API", id);
}
