// This desktop has one Japanese locale. Guest strings are always UTF-16LE.
enum { PictureLimit = 255, FormatLimit = 1024 };
typedef struct {
    unsigned count;
    u16 words[FormatLimit];
} Formatted;
static int japanese_locale(u64 name, int named) {
    u32 id = named ? named_locale(name, NameLookup) : guest_lcid(name);
    return specific_locale(id) == LocaleJaJapan;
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
// Only unsigned, explicitly numeric fields accept LOCALE_RETURN_NUMBER.
// A value of zero is distinct from a missing numeric representation.
static int japanese_number(u32 kind) {
    switch (kind) {
    case 1:
    case 9:
        return LocaleJaJapan;
    case 5:
    case 10:
        return 81;
    case 0x11:
        return 2;
    case 0x12:
        return 1;
    case 0xd:
        return 0;
    case 0x19:
    case 0x1a:
    case 0x1b:
        return 0;
    case 0x21:
        return 2;
    case 0x23:
        return 1;
    case 0x25:
        return 0;
    case 0x1009:
        return 1;
    case 0x100c:
        return 6;
    case 0x100d:
        return 0;
    default:
        return -1;
    }
}
static int japanese_text(Formatted *s, u32 kind) {
    const u16 *text = 0;
    switch (kind) {
    case 1:
    case 9:
        text = u"0411";
        break;
    case 3:
        text = u"JPN";
        break;
    case 4:
        text = u"日本語";
        break;
    case 7:
        text = u"JPN";
        break;
    case 8:
        text = u"日本";
        break;
    case 0xc:
    case 0xf:
        text = u",";
        break;
    case 0xe:
        text = u".";
        break;
    case 0x10:
        text = u"3;0";
        break;
    case 0x13:
        text = u"0123456789";
        break;
    case 0x14:
        text = u"¥";
        break;
    case 0x15:
        text = u"JPY";
        break;
    case 0x1d:
        text = u"/";
        break;
    case 0x1e:
        text = u":";
        break;
    case 0x59:
        text = u"ja";
        break;
    case 0x5a:
        text = u"JP";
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
    default: {
        int value = japanese_number(kind);
        if (value >= 0)
            add_digits(s, value, 1);
        else if (kind >= 0x2a && kind < 0x38)
            weekday_name(s, (kind - 0x2a + 1) % 7, kind < 0x31);
        else if (kind >= 0x38 && kind < 0x50) {
            add_digits(s, (kind - 0x38) % 12 + 1, 1);
            if (kind < 0x44)
                add_word(s, u'月');
        } else
            return error(1004);
    }
    }
    if (text)
        add_string(s, text);
    return 1;
}
static u64 locale_info(unsigned id, const u64 *a) {
    int ansi = id == ApiGetLocaleInfoA, cap = a[3];
    u32 lcid = id == ApiGetLocaleInfoEx ? named_locale(a[0], NameLookup) : guest_lcid(a[0]);
    if (!lcid || cap < 0 || (cap && !a[2]))
        return error(87);
    u32 kind = (u32)a[1] & 0x1fffffffu;
    int japan = specific_locale(lcid) == LocaleJaJapan;
    // 0x999 matched the OEM value in both forms on the reference hosts.
    // Its numeric value does not install an extra encoder in this profile.
    int codepage = kind == 0x999 || kind == 11 ? (japan ? 932 : 437)
                   : kind == 0x1004            ? (japan ? 932 : 1252)
                                               : 0;
    if ((u32)a[1] & 0x20000000u) {
        int value = codepage ? codepage : japan ? japanese_number(kind) : -1;
        if (kind == 1 && scripted_locale(lcid))
            value = LocaleCustom;
        if (value < 0)
            return error(1004);
        int need = ansi ? 4 : 2;
        if (cap) {
            if (cap < need)
                return error(122);
            save(a[2], 4, value);
        }
        return need;
    }
    Formatted s = {0};
    if (kind == 0x5c) {
        const u16 *tag = locale_tag(lcid);
        if (!tag)
            return error(87);
        add_string(&s, tag);
    } else if (kind == 1 && scripted_locale(lcid))
        add_string(&s, u"1000");
    else if (codepage)
        add_digits(&s, codepage, 1);
    else if (!japan)
        return error(50);
    else if (!japanese_text(&s, kind))
        return 0;
    add_word(&s, 0);
    if (!ansi)
        return put_words(&s, a[2], cap);
    u8 bytes[2 * FormatLimit];
    unsigned n = 0;
    for (unsigned i = 0; i < s.count; i++) {
        unsigned count = encode_sjis(s.words[i], bytes + n);
        if (!count) {
            int fit = japanese_fallback(s.words[i], bytes + n);
            if (fit <= 0)
                return error(1113);
            count = fit;
        }
        if (cap && n + count > (unsigned)cap) {
            if (n)
                memcpy(access_at(a[2], n, W), bytes, n);
            return error(122);
        }
        n += count;
    }
    if (cap)
        memcpy(access_at(a[2], n, W), bytes, n);
    return n;
}
