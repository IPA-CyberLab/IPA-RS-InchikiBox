// Proleptic Gregorian calendar, Sunday in the first column.
typedef struct {
    unsigned year, month, day;
} Date;
static unsigned days_in(unsigned year, unsigned month) {
    static const unsigned char normal[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return normal[month] + (month == 2 && !(year % 4) && (year % 100 || !(year % 400)));
}
static unsigned first_column(Date d) {
    unsigned y = d.year - 1;
    unsigned count = y + y / 4 - y / 100 + y / 400 + 1;
    for (unsigned i = 1; i < d.month; i++)
        count += days_in(d.year, i);
    return count % 7;
}
static int move_month(Date *d, int diff) {
    int offset = (int)(12 * d->year + d->month - 1) + diff;
    if (offset < 1900 * 12 || offset >= 2100 * 12)
        return 0;
    d->year = offset / 12;
    d->month = offset % 12 + 1;
    unsigned max = days_in(d->year, d->month);
    if (d->day > max)
        d->day = max;
    return 1;
}
static int move_day(Date *d, int diff) {
    Date next = *d;
    int n = (int)next.day + diff;
    while (n < 1) {
        if (!move_month(&next, -1))
            return 0;
        n += days_in(next.year, next.month);
    }
    while (n > (int)days_in(next.year, next.month)) {
        n -= days_in(next.year, next.month);
        if (!move_month(&next, 1))
            return 0;
    }
    next.day = n;
    *d = next;
    return 1;
}
