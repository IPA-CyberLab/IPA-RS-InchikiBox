#include "jlocale.h"
typedef struct {
    u32 first;
    u16 name[3];
} Era;
// The Japanese alternate calendar in this profile starts in 1868.
static const Era *era_on(Civil d) {
    static const Era eras[] = {{20190501, u"令和"},
                               {19890108, u"平成"},
                               {19261225, u"昭和"},
                               {19120730, u"大正"},
                               {18680101, u"明治"}};
    unsigned day = d.year * 10000 + d.month * 100 + d.day;
    for (unsigned i = 0; i < sizeof eras / sizeof *eras; i++)
        if (day >= eras[i].first)
            return &eras[i];
    return 0;
}
static void date_part(Formatted *s, Civil d, const Era *era, u16 c, unsigned n, const u16 *next) {
    switch (c) {
    case 'g':
        add_string(s, era ? era->name : u"西暦");
        break;
    case 'y': {
        unsigned year = era ? d.year - era->first / 10000 + 1 : d.year;
        if (era && year == 1 && (*next == u'年' || (next[0] == '\'' && next[1] == u'年')))
            add_word(s, u'元');
        else if (n <= 2)
            add_digits(s, year % 100, n);
        else
            add_digits(s, year, era ? 2 : 4);
        break;
    }
    case 'M':
        add_digits(s, d.month, n == 2 ? 2 : 1);
        if (n >= 4)
            add_word(s, u'月');
        break;
    case 'd':
        if (n <= 2)
            add_digits(s, d.day, n);
        else
            weekday_name(s, (days_elapsed(d) + 1) % 7, n >= 4);
        break;
    default:
        while (n--)
            add_word(s, c);
    }
}
static void time_part(Formatted *s, Civil d, u16 c, unsigned n, u32 flags) {
    unsigned width = n > 1 ? 2 : 1;
    switch (c) {
    case 'h':
    case 'H':
        add_digits(s, c == 'H' || (flags & 8) ? d.hour : 1 + (d.hour + 11) % 12, width);
        break;
    case 'm':
        add_digits(s, d.minute, width);
        break;
    case 's':
        add_digits(s, d.second, width);
        break;
    case 't': {
        const u16 *marker = d.hour >= 12 ? afternoon : morning;
        add_word(s, marker[0]);
        if (width == 2)
            add_word(s, marker[1]);
        break;
    }
    default:
        while (n--)
            add_word(s, c);
    }
}
static u64 calendar_api(unsigned id, const u64 *a) {
    if (id == ApiGetLocaleInfoEx || id == ApiGetLocaleInfoW || id == ApiGetLocaleInfoA)
        return locale_info(id, a);
    int date = id == ApiGetDateFormatEx || id == ApiGetDateFormatW;
    int named = id == ApiGetTimeFormatEx || id == ApiGetDateFormatEx;
    if (!date && id != ApiGetTimeFormatEx && id != ApiGetTimeFormatW)
        fail("unknown calendar API", id);
    if (!japanese_locale(a[0], named) || (id == ApiGetDateFormatEx && a[6]))
        return error(87);
    u32 flags = (u32)a[1] & 0x3fffffffu;
    if (flags & ~15u)
        return error(1004);
    Civil d = a[2] ? read_civil(a[2]) : civil_time(wall_ticks(1));
    const u16 *pattern;
    const Era *era = 0;
    if (date) {
        if (!valid_date(d))
            return error(87);
        unsigned style = flags & ~4u;
        if ((a[3] && style) || (style && style != 1 && style != 2 && style != 8))
            return error(1004);
        if (flags & 4) {
            era = era_on(d);
            if (!era)
                return error(87);
            pattern = style == 8 ? u"ggy年M月" : u"ggy年M月d日";
        } else
            pattern = style == 8 ? year_month : style == 2 ? long_date : short_date;
    } else {
        if (!valid_time(d))
            return error(87);
        if (a[3] && (flags & 7))
            return error(1004);
        pattern = flags & 1 ? u"H" : flags & 2 ? short_time : long_time;
    }
    u16 custom[PictureLimit + 1];
    if (a[3]) {
        for (unsigned i = 0;; i++) {
            if (i > PictureLimit)
                return error(87);
            custom[i] = load(a[3] + 2 * i, 2);
            if (!custom[i])
                break;
        }
        pattern = custom;
    }
    Formatted s;
    s.count = 0;
    int quoted = 0;
    for (unsigned i = 0; pattern[i];) {
        unsigned start = i;
        u16 c = pattern[i++];
        if (c == '\'') {
            if (quoted && pattern[i] == '\'') {
                add_word(&s, c);
                i++;
            } else
                quoted = !quoted;
        } else if (quoted)
            add_word(&s, c);
        else {
            while (pattern[i] == c)
                i++;
            if (date)
                date_part(&s, d, era, c, i - start, pattern + i);
            else
                time_part(&s, d, c, i - start, flags);
        }
    }
    add_word(&s, 0);
    return put_words(&s, a[4], (int)a[5]);
}
