// Bounded word comparison. Compare the primary Latin/digit weights
// first, then the first case difference. Japanese text can be tested
// for equality, including kana and width folding, without importing a
// platform-specific Japanese sort table.
enum { IgnoreCase = 1, IgnoreKana = 0x10000, IgnoreWidth = 0x20000 };
typedef struct {
    const u8 *bytes;
    unsigned len, pos;
} TextCursor;
static TextCursor text_cursor(u64 ptr, int count) {
    unsigned n = nls_length(ptr, count, 2, 0);
    return (TextCursor){n ? access_at(ptr, 2 * n, R) : 0, n, 0};
}
static unsigned next_weight(TextCursor *s, u32 flags) {
    while (s->pos < s->len) {
        u16 c = decode(s->bytes + 2 * s->pos++, 2);
        if (!c)
            continue;
        if (flags & IgnoreWidth) {
            if (c >= 0xff01 && c <= 0xff5e)
                c -= 0xfee0;
            else if (c == 0x3000)
                c = ' ';
            else if (c >= 0xff61 && c <= 0xff9f)
                c = widen_character(c);
        }
        if (c >= 0x3041 && c <= 0x30ff && s->pos < s->len) {
            u16 mark = decode(s->bytes + 2 * s->pos, 2);
            if (mark == 0x3099 || mark == 0x309a ||
                ((flags & IgnoreWidth) && (mark == 0xff9e || mark == 0xff9f))) {
                u16 combined = compose_kana(c, mark);
                if (combined) {
                    c = combined;
                    s->pos++;
                }
            }
        }
        if (flags & IgnoreKana)
            c = kana_script(c, MapKata);
        return c;
    }
    return 0;
}
static int basic_weight(unsigned c) {
    return c == ' ' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z');
}
static u32 compare_words(u64 left, int ln, u64 right, int rn, u32 flags) {
    TextCursor a = text_cursor(left, ln), b = text_cursor(right, rn);
    unsigned secondary = 2;
    for (;;) {
        unsigned x = next_weight(&a, flags), y = next_weight(&b, flags);
        if (!x || !y)
            return x == y ? secondary : x ? 3 : 1;
        if (x == y)
            continue;
        int l = nls_case(x, 0), r = nls_case(y, 0);
        if (l < 0 || r < 0)
            return error(50);
        if (l != r) {
            if (!basic_weight(l) || !basic_weight(r))
                return error(50);
            return l < r ? 1 : 3;
        }
        if (!(flags & IgnoreCase) && secondary == 2)
            secondary = l == (int)x ? 3 : 1;
    }
}
static u32 compare_language(unsigned id, const u64 *a) {
    if (id == ApilstrcmpW || id == ApilstrcmpiW) {
        if (!a[0] || !a[1])
            fail("lstrcmp null string", id);
        unsigned v = compare_words(a[0], -1, a[1], -1, id == ApilstrcmpiW);
        // lstrcmp has no out-of-band failure result. Never turn a
        // missing sort weight into equality or a guessed ordering.
        if (!v)
            fail("lstrcmp unsupported sort weight", id);
        return v - 2;
    }
    int named = id == ApiCompareStringEx;
    u32 locale = named ? named_locale(a[0], NameLookup) : guest_lcid(a[0]);
    if (!locale || !a[2] || !a[4] || (named && (a[6] || a[7] || a[8])))
        return error(87);
    if ((u32)a[1] & ~(IgnoreCase | IgnoreKana | IgnoreWidth))
        return error(1004);
    return compare_words(a[2], a[3], a[4], a[5], a[1]);
}
