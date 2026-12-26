// Conversion is independent of host time_t, time zone and locale. Only
// read/write the eight little-endian words at the SYSTEMTIME boundary.
typedef struct {
    unsigned year, month, weekday, day, hour, minute, second, ms;
} Civil;
static Civil read_civil(u64 addr) {
    const u8 *p = access_at(addr, 16, R);
    return (Civil){decode(p, 2),     decode(p + 2, 2),  decode(p + 4, 2),  decode(p + 6, 2),
                   decode(p + 8, 2), decode(p + 10, 2), decode(p + 12, 2), decode(p + 14, 2)};
}
static void write_civil(u64 addr, Civil d) {
    u8 *p = access_at(addr, 16, W);
    encode(p, 2, d.year);
    encode(p + 2, 2, d.month);
    encode(p + 4, 2, d.weekday);
    encode(p + 6, 2, d.day);
    encode(p + 8, 2, d.hour);
    encode(p + 10, 2, d.minute);
    encode(p + 12, 2, d.second);
    encode(p + 14, 2, d.ms);
}
static unsigned month_days(unsigned y, unsigned m) {
    static const u8 lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return lengths[m - 1] + (m == 2 && y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
}
static int valid_date(Civil d) {
    return d.year >= 1601 && d.year <= 30827 && d.month >= 1 && d.month <= 12 && d.day >= 1 &&
           d.day <= month_days(d.year, d.month);
}
static int valid_time(Civil d) {
    return d.hour < 24 && d.minute < 60 && d.second < 60 && d.ms < 1000;
}
static unsigned years_elapsed(unsigned year) {
    unsigned y = year - 1;
    return y * 365 + y / 4 - y / 100 + y / 400 - (1600 * 365 + 400 - 16 + 4);
}
static unsigned days_elapsed(Civil d) {
    unsigned days = years_elapsed(d.year) + d.day - 1;
    for (unsigned i = 1; i < d.month; i++)
        days += month_days(d.year, i);
    return days;
}
#define TICKS_PER_SECOND 10000000ul
#define TICKS_PER_DAY (86400 * TICKS_PER_SECOND)
#define JST_OFFSET (9 * 3600 * TICKS_PER_SECOND)
static u64 file_ticks(Civil d) {
    unsigned seconds = d.hour * 3600 + d.minute * 60 + d.second;
    return days_elapsed(d) * TICKS_PER_DAY + seconds * TICKS_PER_SECOND + d.ms * 10000ul;
}
// Limit input to the nonnegative signed FILETIME range before conversion.
static Civil civil_time(u64 ticks) {
    unsigned days = ticks / TICKS_PER_DAY;
    unsigned seconds = ticks % TICKS_PER_DAY / TICKS_PER_SECOND;
    unsigned lo = 1601, hi = 30829;
    while (lo + 1 < hi) {
        unsigned mid = (lo + hi) / 2;
        if (years_elapsed(mid) > days)
            hi = mid;
        else
            lo = mid;
    }
    unsigned rest = days - years_elapsed(lo), month = 1;
    while (rest >= month_days(lo, month)) {
        rest -= month_days(lo, month);
        month++;
    }
    return (Civil){lo,
                   month,
                   (days + 1) % 7,
                   rest + 1,
                   seconds / 3600,
                   (seconds / 60) % 60,
                   seconds % 60,
                   (ticks / 10000) % 1000};
}
