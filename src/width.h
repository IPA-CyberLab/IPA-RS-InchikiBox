enum {
    MapLower = 0x100,
    MapUpper = 0x200,
    MapCase = 0x300,
    MapHira = 0x100000,
    MapKata = 0x200000,
    MapHalf = 0x400000,
    MapFull = 0x800000
};
// U+FF61..FF9F in code point order. Keep script conversion separate from
// width conversion: one changes the syllabary, the other can change length.
static const u16 wide_kana[] =
    u"。「」、・ヲァィゥェォャュョッーアイウエオカキクケコサシスセソタチツテト"
    u"ナニヌネノハヒフヘホマミムメモヤユヨラリルレロワン゛゜";
_Static_assert(sizeof wide_kana / sizeof *wide_kana == 64, "half-width kana block");
static u16 widen_character(u16 c) {
    if (c == 0x309b || c == 0x309c)
        return c - 2;
    if (c == 0xff9e || c == 0xff9f)
        return c == 0xff9e ? 0x3099 : 0x309a;
    if (c >= 0x21 && c <= 0x7e && c != 0x5c)
        return c + 0xfee0;
    if (c >= 0xff61 && c <= 0xff9f)
        return wide_kana[c - 0xff61];
    switch (c) {
    case ' ':
        return 0x3000;
    case 0xa2:
        return 0xffe0;
    case 0xa3:
        return 0xffe1;
    case 0xac:
        return 0xffe2;
    case 0xaf:
        return 0xffe3;
    case 0xa6:
        return 0xffe4;
    case 0xa5:
        return 0xffe5;
    default:
        return c;
    }
}
static u16 narrow_character(u16 c) {
    if (c >= 0xff01 && c <= 0xff5e && c != 0xff3c)
        return c - 0xfee0;
    if (c >= 0x3000 && c <= 0x30ff)
        for (unsigned i = 0; i < 63; i++)
            if (wide_kana[i] == c)
                return 0xff61 + i;
    switch (c) {
    case 0x3000:
        return ' ';
    case 0xffe0:
        return 0xa2;
    case 0xffe1:
        return 0xa3;
    case 0xffe2:
        return 0xac;
    case 0xffe3:
        return 0xaf;
    case 0xffe4:
        return 0xa6;
    case 0xffe5:
        return 0xa5;
    case 0x3099:
        return 0xff9e;
    case 0x309a:
        return 0xff9f;
    default:
        return c;
    }
}
static u16 kana_script(u16 c, u32 flags) {
    if ((flags & MapKata) && ((c >= 0x3041 && c <= 0x3096) || c == 0x309d || c == 0x309e))
        return c + 0x60;
    if ((flags & MapHira) && ((c >= 0x30a1 && c <= 0x30f6) || c == 0x30fd || c == 0x30fe))
        return c - 0x60;
    return c;
}
// The dakuten and handakuten are independent input units in half width.
static const u16 unvoiced_kana[] = u"ウカキクケコサシスセソタチツテトハヒフヘホワヰヱヲヽ";
static const u16 voiced_kana[] = u"ヴガギグゲゴザジズゼゾダヂヅデドバビブベボヷヸヹヺヾ";
_Static_assert(sizeof unvoiced_kana == sizeof voiced_kana, "voiced kana");
static u16 compose_kana(u16 c, u16 accent) {
    if (c < 0x3041 || c > 0x30ff)
        return 0;
    u16 k = kana_script(c, MapKata), v = 0;
    if (accent == 0x3099 || accent == 0x309b || accent == 0xff9e) {
        for (unsigned i = 0; unvoiced_kana[i]; i++)
            if (k == unvoiced_kana[i]) {
                v = voiced_kana[i];
                break;
            }
    } else if (accent == 0x309a || accent == 0x309c || accent == 0xff9f) {
        if (k >= 0x30cf && k <= 0x30db && (k - 0x30cf) % 3 == 0)
            v = k + 2;
    }
    if (c == k)
        return v;
    u16 hira = kana_script(v, MapHira);
    return hira == v ? 0 : hira;
}
static unsigned split_kana(u16 c, u16 *out) {
    if (c >= 0x30a1 && c <= 0x30ff) {
        u16 base = 0, mark = 0xff9e;
        if (c >= 0x30d1 && c <= 0x30dd && (c - 0x30d1) % 3 == 0) {
            base = c - 2;
            mark = 0xff9f;
        } else {
            for (unsigned i = 0; voiced_kana[i]; i++)
                if (c == voiced_kana[i]) {
                    base = unvoiced_kana[i];
                    break;
                }
        }
        if (base) {
            out[0] = narrow_character(base);
            out[1] = mark;
            return 2;
        }
    }
    out[0] = narrow_character(c);
    return 1;
}
static u16 map_input(const u8 *src, unsigned left, int ansi, unsigned *used) {
    if (!ansi) {
        *used = 1;
        return decode(src, 2);
    }
    u32 c = decode_sjis(src, left, used);
    if (c != ~0u)
        return c;
    *used = left > 1 && src[1] ? 2 : 1;
    return 0x30fb;
}
// Limited Latin composition used alongside kana when normalizing width.
static u16 accented_vowel(u16 c) {
    static const u16 plain[] = u"AEIOUYaeiouy";
    static const u16 acute[] = u"ÁÉÍÓÚÝáéíóúý";
    for (unsigned i = 0; plain[i]; i++)
        if (c == plain[i])
            return acute[i];
    return 0;
}
static int word_letter(u16 c) {
    return (c >= 0x3041 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff) ||
           (c >= 0xff66 && c <= 0xff9f) || nls_case(c, 0) != nls_case(c, 1);
}
static int map_casing(u8 *bytes, unsigned length, unsigned mode) {
    for (unsigned i = 0; i < length;) {
        u16 c = decode(bytes + 2 * i, 2);
        if (mode != MapCase || !word_letter(c)) {
            int value = nls_case(c, mode == MapLower);
            if (value < 0)
                return 0;
            encode(bytes + 2 * i++, 2, value);
            continue;
        }
        // Preserve acronyms. An apostrophe inside a word is not a boundary.
        unsigned begin = i;
        int mixed = 0;
        for (; i < length; i++) {
            c = decode(bytes + 2 * i, 2);
            if (!word_letter(c) && c != '\'')
                break;
            mixed |= nls_case(c, 0) != c;
        }
        if (!mixed)
            continue;
        for (unsigned j = begin; j < i; j++) {
            int value = nls_case(decode(bytes + 2 * j, 2), j != begin);
            if (value < 0)
                return 0;
            encode(bytes + 2 * j, 2, value);
        }
    }
    return 1;
}
static u32 map_string(unsigned id, const u64 *a) {
    u32 flags = a[1];
    int named = id == ApiLCMapStringEx, ansi = id == ApiLCMapStringA, cap = a[5];
    u32 locale = named ? named_locale(a[0], NameLookup) : guest_lcid(a[0]);
    if (!locale || !a[2] || !(int)a[3] || cap < 0 || (cap && !a[4]))
        return error(87);
    if (named && (a[6] || a[7] || a[8]))
        return error(87);
    if (!flags || flags & ~(MapCase | MapHira | MapKata | MapFull | MapHalf) ||
        ((flags & MapHira) && (flags & MapKata)) || ((flags & MapHalf) && (flags & MapFull)))
        return error(1004);
    if (ansi && specific_locale(locale) != LocaleJaJapan)
        return error(50);
    if (a[2] == a[4] && flags & ~MapCase)
        return error(87);
    unsigned unit = ansi ? 1 : 2;
    unsigned len = nls_length(a[2], a[3], unit, 1);
    const u8 *src = access_at(a[2], unit * len, R);
    int title = (flags & MapCase) == MapCase;
    if (!ansi && cap && !(flags & (MapFull | MapHalf)) && (unsigned)cap < len)
        return error(122);
    // Each input unit produces at most two UTF-16 units. Complete the
    // script/width pass before casing. Windows can expose the uncased
    // prefix to a caller whose capacity is exhausted during this pass.
    u8 *output = nls_work.bytes;
    unsigned written = 0;
    for (unsigned i = 0; i < len;) {
        unsigned used;
        u16 c = map_input(src + i * unit, len - i, ansi, &used);
        i += used;
        if (flags & MapFull) {
            u16 voiced = 0;
            if (i < len) {
                u16 next = map_input(src + i * unit, len - i, ansi, &used);
                voiced = compose_kana(widen_character(c), next);
                if (!voiced && next == 0x301)
                    voiced = accented_vowel(c);
                if (voiced)
                    i += used;
            }
            c = voiced ? voiced : widen_character(c);
        }
        c = kana_script(c, flags);
        u16 chars[2] = {c};
        unsigned n = flags & MapHalf ? split_kana(c, chars) : 1;
        for (unsigned j = 0; j < n; j++) {
            if (!ansi && cap && written == (unsigned)cap) {
                memcpy(access_at(a[4], 2 * written, W), output, 2 * written);
                return error(122);
            }
            encode(output + 2 * written++, 2, chars[j]);
        }
    }
    if ((flags & MapCase) && !map_casing(output, written, flags & MapCase))
        return error(50);
    if (ansi) {
        // In place: a CP932 unit occupies at most the two consumed bytes.
        unsigned off = 0;
        for (unsigned j = 0; j < written; j++) {
            u8 bytes[2];
            u16 value = decode(output + 2 * j, 2);
            unsigned width = encode_sjis(value, bytes);
            if (!width) {
                int fit = japanese_fallback(value, bytes);
                if (fit < 0)
                    return error(50);
                if (!fit) {
                    bytes[0] = '?';
                    fit = 1;
                }
                width = fit;
            }
            if (cap && off + width > (unsigned)cap) {
                if (off)
                    memcpy(access_at(a[4], off, W), output, off);
                return error(122);
            }
            memcpy(output + off, bytes, width);
            off += width;
        }
        written = off;
    }
    if (cap && written) {
        if (title) {
            static int title_initialized;
            if (!title_initialized) {
                last_error = 0;
                title_initialized = 1;
            }
        }
        memcpy(access_at(a[4], unit * written, W), output, unit * written);
    }
    return written;
}
