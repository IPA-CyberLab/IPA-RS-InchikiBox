// All zone rules and SYSTEMTIME fields come through the Windows ABI. Never
// consult /etc/localtime, the host process timezone, or guest-named files.
enum { ZoneBytes = 172, DynamicBytes = 432, ZoneKey = 172, ZoneDisabled = 428 };
typedef struct {
    const u16 *key, *winter, *summer;
    int bias;
    unsigned since;
    Civil start[2];
} ZoneDefinition;
// Only supported guest profiles are described here, not an installed-zone
// enumeration. For Pacific time retain the 2007 rule used by this target.
static const ZoneDefinition tokyo = {.key = u"Tokyo Standard Time",
                                     .winter = u"東京 (標準時)",
                                     .summer = u"東京 (夏時間)",
                                     .bias = -540,
                                     .since = 1601};
static const ZoneDefinition pacific = {u"Pacific Standard Time",
                                       u"太平洋標準時",
                                       u"太平洋夏時間",
                                       480,
                                       2007,
                                       {{0, 11, 0, 1, 2, 0, 0, 0}, {0, 3, 0, 2, 2, 0, 0, 0}}};
static void zone_string(u8 *field, const u16 *text) {
    for (unsigned i = 0; text[i]; ++i)
        encode(field + 2 * i, 2, text[i]);
}
static void write_zone(u64 destination, const ZoneDefinition *definition, int dynamic) {
    unsigned size = dynamic ? DynamicBytes : ZoneBytes;
    u8 *out = access_at(destination, size, W);
    memset(out, 0, size);
    encode(out, 4, (u32)definition->bias);
    zone_string(out + 4, definition->winter);
    write_civil(destination + 68, definition->start[0]);
    zone_string(out + 88, definition->summer);
    write_civil(destination + 152, definition->start[1]);
    // Exposed even with zero transition dates. The conversion ignores
    // this bias in that case.
    encode(out + 168, 4, (u32)-60);
    if (dynamic)
        zone_string(out + ZoneKey, definition->key);
}
static unsigned zone_upper(unsigned c) {
    return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
}
static int zone_key_matches(const u8 *p, const u16 *key) {
    for (unsigned i = 0; i < 128; ++i) {
        if (zone_upper(decode(p + ZoneKey + i * 2, 2)) != zone_upper(key[i]))
            return 0;
        if (!key[i])
            return 1;
    }
    return 0;
}
static const ZoneDefinition *named_zone(u64 source, unsigned year) {
    if (!source)
        return &tokyo;
    // Resolve the supplied key for the requested year. The cached bias
    // and disabled flag are not substitutes for a missing key.
    const u8 *p = access_at(source, DynamicBytes, R);
    if (zone_key_matches(p, tokyo.key))
        return &tokyo;
    if (year >= pacific.since && zone_key_matches(p, pacific.key))
        return &pacific;
    error(decode(p + ZoneKey, 2) ? 50 : 2);
    return 0;
}
static u64 zone_query(unsigned id, const u64 *a) {
    if (id == ApiGetTimeZoneInformationForYear) {
        unsigned year = (u16)a[0];
        if (!a[2] || year < 1601 || year > 30827)
            return error(87);
        const ZoneDefinition *zone = named_zone(a[1], year);
        if (!zone)
            return 0;
        write_zone(a[2], zone, 0);
        return 1;
    }
    if (!a[0]) {
        error(87);
        return 0xffffffffu;
    }
    write_zone(a[0], &tokyo, id == ApiGetDynamicTimeZoneInformation);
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
static int zone_rules(ZoneRules *z, u64 source, int dynamic, unsigned year) {
    z->seasonal = 0;
    if (dynamic || !source) {
        const ZoneDefinition *zone = named_zone(source, year);
        if (!zone)
            return 0;
        z->minutes[0] = zone->bias;
        if (zone->start[0].month) {
            z->minutes[1] = zone->bias - 60;
            z->start[0] = zone->start[0];
            z->start[1] = zone->start[1];
            z->seasonal = 1;
        }
        return 1;
    }
    const u8 *p = access_at(source, ZoneBytes, R);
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
    Civil d = read_civil(a[1]);
    if (!zone_rules(&z, a[0], extended, d.year))
        return 0;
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
