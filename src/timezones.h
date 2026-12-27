// All zone rules and SYSTEMTIME fields come through the Windows ABI. Never
// consult /etc/localtime, the host process timezone, or guest-named files.
enum { ZoneBytes = 172, DynamicBytes = 432, ZoneKey = 172, ZoneDisabled = 428 };
static const u16 tokyo_key[] = u"Tokyo Standard Time";
static void zone_string(u8 *field, const u16 *text) {
    for (unsigned i = 0; text[i]; ++i)
        encode(field + 2 * i, 2, text[i]);
}
static void write_tokyo(u64 destination, int dynamic) {
    unsigned size = dynamic ? DynamicBytes : ZoneBytes;
    u8 *out = access_at(destination, size, W);
    memset(out, 0, size);
    encode(out, 4, (u32)-540);
    zone_string(out + 4, u"東京 (標準時)");
    zone_string(out + 88, u"東京 (夏時間)");
    // Exposed by GetTimeZoneInformationForYear, ignored for conversions
    // when neither date has a month. Keep these two facts separate.
    encode(out + 168, 4, (u32)-60);
    if (dynamic)
        zone_string(out + ZoneKey, tokyo_key);
}
static int tokyo_name(const u8 *p) {
    for (unsigned i = 0; i < sizeof tokyo_key / sizeof *tokyo_key; ++i) {
        unsigned a = decode(p + ZoneKey + i * 2, 2), b = tokyo_key[i];
        if (a >= 'A' && a <= 'Z')
            a += 'a' - 'A';
        if (b >= 'A' && b <= 'Z')
            b += 'a' - 'A';
        if (a != b)
            return 0;
    }
    return 1;
}
static u64 zone_query(unsigned id, const u64 *a) {
    if (id == ApiGetTimeZoneInformationForYear) {
        unsigned year = (u16)a[0];
        if (!a[2] || year < 1601 || year > 30827)
            return error(87);
        if (a[1] && !tokyo_name(access_at(a[1], DynamicBytes, R)))
            return error(50);
        write_tokyo(a[2], 0);
        return 1;
    }
    if (!a[0]) {
        error(87);
        return 0xffffffffu;
    }
    write_tokyo(a[0], id == ApiGetDynamicTimeZoneInformation);
    // With no transition dates the current zone has TIME_ZONE_ID_UNKNOWN.
    return 0;
}

// Use signed milliseconds to compare cutovers on either side of 1601
// without underflow. A SYSTEMTIME has no sub-millisecond precision.
static long zone_millis(Civil d) {
    return file_ticks(d) / 10000;
}
typedef struct {
    // Index 0 is standard time, 1 is daylight time. start[i] marks
    // entry into i and is expressed using the *previous* local offset.
    long minutes[2];
    Civil start[2];
    int seasonal;
} ZoneRules;
static int zone_valid_rule(Civil d) {
    if (!valid_time(d) || !d.month || d.month > 12)
        return 0;
    if (d.year)
        return valid_date(d);
    return d.weekday <= 6 && d.day && d.day <= 5;
}
static int zone_rules(ZoneRules *z, u64 source, int dynamic) {
    z->seasonal = 0;
    z->minutes[0] = -540;
    if (!source)
        return 1;
    const u8 *p = access_at(source, dynamic ? DynamicBytes : ZoneBytes, R);
    if (dynamic && !p[ZoneDisabled]) {
        if (!decode(p + ZoneKey, 2))
            return error(2);
        if (tokyo_name(p))
            return 1;
        return error(50);
    }
    long base = (int)decode(p, 4);
    if (base < -1440 || base > 1440)
        return error(87);
    z->minutes[0] = base;
    z->start[0] = read_civil(source + 68);
    z->start[1] = read_civil(source + 152);
    if (!z->start[0].month && !z->start[1].month)
        return 1;
    if (!z->start[0].month || !z->start[1].month)
        return error(50);
    if (z->start[0].year != z->start[1].year)
        return error(50);
    for (unsigned i = 0; i < 2; ++i) {
        z->minutes[i] = base + (int)decode(p + (i ? 168 : 84), 4);
        if (!zone_valid_rule(z->start[i]) || z->minutes[i] < -1440 || z->minutes[i] > 1440)
            return error(87);
    }
    z->seasonal = 1;
    return 1;
}
static Civil zone_transition(Civil d, unsigned year) {
    if (!d.year) {
        unsigned week = d.day;
        d.year = year;
        d.day = 1;
        unsigned first = (days_elapsed(d) + 1) % 7;
        d.day += (7 + d.weekday - first) % 7 + 7 * (week - 1);
        if (d.day > month_days(year, d.month))
            d.day -= 7; // Week 5 always means the final such weekday.
    }
    return d;
}
static int zone_at_utc(const ZoneRules *z, long utc_ms, unsigned year) {
    // Compare the most recent cutover in UTC. Neighboring years account
    // for a date change at midnight, including the southern hemisphere.
    int fixed = z->start[0].year != 0;
    unsigned first = fixed ? z->start[0].year : year - (year > 1601);
    unsigned last = fixed ? first : year + (year < 30827);
    int active = -1, initial = -1;
    long latest = 0, earliest = 0;
    for (unsigned y = first; y <= last; ++y)
        for (int i = 0; i <= 1; ++i) {
            Civil d = zone_transition(z->start[i], y);
            long cutover = zone_millis(d) + z->minutes[!i] * 60000;
            if (initial < 0 || cutover < earliest) {
                initial = !i;
                earliest = cutover;
            }
            if (cutover <= utc_ms && (active < 0 || cutover > latest)) {
                active = i;
                latest = cutover;
            }
        }
    return active < 0 ? initial : active;
}
static u64 translate_zone(unsigned id, const u64 *a) {
    int reverse =
        id == ApiTzSpecificLocalTimeToSystemTime || id == ApiTzSpecificLocalTimeToSystemTimeEx;
    int extended =
        id == ApiSystemTimeToTzSpecificLocalTimeEx || id == ApiTzSpecificLocalTimeToSystemTimeEx;
    if (!a[1] || !a[2])
        return error(87);
    ZoneRules z;
    if (!zone_rules(&z, a[0], extended))
        return 0;
    Civil d = read_civil(a[1]);
    if (!valid_date(d) || !valid_time(d))
        return error(87);
    long value = zone_millis(d);
    int summer = 0;
    if (z.seasonal) {
        if (!reverse) {
            summer = zone_at_utc(&z, value, d.year);
        } else {
            // Test the two UTC candidates. Both are valid in the overlap,
            // neither in the gap. The documented gap policy differs for Ex.
            int dst = zone_at_utc(&z, value + z.minutes[1] * 60000, d.year);
            int standard = !zone_at_utc(&z, value + z.minutes[0] * 60000, d.year);
            summer = dst || (!standard && !extended);
        }
    }
    value += z.minutes[summer] * (reverse ? 60000 : -60000);
    if (value < 0 || (u64)value > ((1ul << 63) - 1) / 10000)
        return error(87);
    write_civil(a[2], civil_time((u64)value * 10000));
    return 1;
}
