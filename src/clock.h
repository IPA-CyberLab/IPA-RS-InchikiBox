// All monotonic clocks within this virtual session use a common epoch.
static u64 uptime_ns(void) {
    Message now = {.op = Timestamp};
    return rpc(&now) - session_start;
}
#include "civil.h"
static u64 wall_ticks(int local) {
    Message now = {.op = FileTimeNow};
    u64 utc = rpc(&now);
    if (utc >= (1ul << 63) - JST_OFFSET)
        fail("system clock out of range", utc);
    return utc + (local ? JST_OFFSET : 0);
}
static u64 translate_zone(unsigned id, const u64 *a) {
    // Windows expresses the bias as minutes to add to local time to get UTC.
    long bias = -540;
    if (a[0]) {
        const u8 *z = access_at(a[0], 172, R);
        if (decode(z + 70, 2) || decode(z + 154, 2))
            return error(50); // Transition rules require a daylight calendar.
        bias = (int)decode(z, 4);
        if (bias < -1440 || bias > 1440)
            return error(87);
    }
    Civil d = read_civil(a[1]);
    if (!valid_date(d) || !valid_time(d))
        return error(87);
    if (id == ApiSystemTimeToTzSpecificLocalTime)
        bias = -bias;
    u64 ticks = file_ticks(d) + (u64)bias * 60 * TICKS_PER_SECOND;
    if (ticks >> 63)
        return error(87);
    write_civil(a[2], civil_time(ticks));
    return 1;
}
static u64 clock_api(unsigned id, const u64 *a) {
    u64 destination = a[0];
    if (id == ApiGetTickCount || id == ApiGetTickCount64) {
        u64 elapsed = uptime_ns() / 1000000;
        return id == ApiGetTickCount ? (u32)elapsed : elapsed;
    }
    if (id == ApiQueryPerformanceCounter || id == ApiQueryPerformanceFrequency) {
        save(destination, 8, id == ApiQueryPerformanceFrequency ? 10000000 : uptime_ns() / 100);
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
    if (id == ApiSystemTimeToTzSpecificLocalTime || id == ApiTzSpecificLocalTimeToSystemTime)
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
