// This desktop has one Japanese locale. Guest strings are always UTF-16LE.
enum { PictureLimit = 255, FormatLimit = 1024 };
typedef struct {
    unsigned count;
    u16 words[FormatLimit];
} Formatted;
static int locale_is(u64 p, const char *name) {
    for (unsigned i = 0;; i++) {
        unsigned c = load(p + 2 * i, 2);
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (c != (unsigned)name[i])
            return 0;
        if (!c)
            return 1;
    }
}
static int japanese_locale(u64 name, int named) {
    if (named)
        return !name || locale_is(name, "ja-jp") || locale_is(name, "ja") ||
               locale_is(name, "!x-sys-default-locale");
    u32 lcid = name;
    return lcid == 0x411 || lcid == 0x400 || lcid == 0x800;
}
static void add_word(Formatted *s, u16 c) {
    if (s->count == FormatLimit)
        fail("NLS format capacity", s->count);
    s->words[s->count++] = c;
}
static void add_string(Formatted *s, const u16 *text) {
    while (*text)
        add_word(s, *text++);
}
static void add_digits(Formatted *s, unsigned value, unsigned width) {
    u16 digits[10];
    unsigned n = 0;
    do {
        digits[n++] = '0' + value % 10;
        value /= 10;
    } while (value);
    while (width > n) {
        add_word(s, '0');
        width--;
    }
    while (n)
        add_word(s, digits[--n]);
}
static u32 put_words(Formatted *s, u64 out, int capacity) {
    if (capacity < 0)
        return error(87);
    if (!capacity)
        return s->count;
    if (!out || (unsigned)capacity < s->count)
        return error(122);
    u8 *bytes = access_at(out, 2 * s->count, W);
    for (unsigned i = 0; i < s->count; i++)
        encode(bytes + 2 * i, 2, s->words[i]);
    return s->count;
}
static void weekday_name(Formatted *s, unsigned index, int full) {
    add_word(s, u"日月火水木金土"[index]);
    if (full)
        add_string(s, u"曜日");
}
static const u16 short_date[] = u"yyyy/MM/dd";
static const u16 long_date[] = u"yyyy'年'M'月'd'日'";
static const u16 year_month[] = u"yyyy'年'M'月'";
static const u16 long_time[] = u"H:mm:ss";
static const u16 short_time[] = u"H:mm";
static const u16 morning[] = u"午前", afternoon[] = u"午後";
static u64 locale_info(unsigned id, const u64 *a) {
    if (!japanese_locale(a[0], id == ApiGetLocaleInfoEx))
        return error(87);
    u32 kind = (u32)a[1] & 0x1fffffffu;
    int number = !!(a[1] & 0x20000000u);
    Formatted s;
    s.count = 0;
    const u16 *text = 0;
    unsigned numeric = 0;
    switch (kind) {
    case 0x5c:
        text = u"ja-JP";
        break;
    case 0x1f:
        text = short_date;
        break;
    case 0x20:
        text = long_date;
        break;
    case 0x1006:
        text = year_month;
        break;
    case 0x78:
        text = u"M月d日";
        break;
    case 0x1003:
        text = long_time;
        break;
    case 0x79:
        text = short_time;
        break;
    case 0x28:
        text = morning;
        break;
    case 0x29:
        text = afternoon;
        break;
    case 0x1004:
        numeric = 932;
        break;
    case 0x1009:
        numeric = 1;
        break; // default Gregorian
    default:
        if (kind >= 0x2a && kind < 0x38)
            weekday_name(&s, (kind - 0x2a + 1) % 7, kind < 0x31);
        else if (kind >= 0x38 && kind < 0x50) {
            add_digits(&s, (kind - 0x38) % 12 + 1, 1);
            if (kind < 0x44)
                add_word(&s, u'月');
        } else
            return error(1004);
    }
    if (number) {
        if (!numeric)
            return error(1004);
        add_word(&s, numeric);
        add_word(&s, numeric >> 16);
    } else {
        if (text)
            add_string(&s, text);
        if (numeric)
            add_digits(&s, numeric, 1);
        add_word(&s, 0);
    }
    return put_words(&s, a[2], (int)a[3]);
}
