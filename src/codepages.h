// ACP, OEMCP and THREAD_ACP all resolve to CP932 in the Japanese profile.
// IsValidCodePage itself accepts a number, not one of those aliases.
static u32 page_number(u32 page) {
    return page == 0 || page == 1 || page == 3 ? profile.ansi : page;
}
static int installed_page(u32 page) {
    return page == Japanese || page == UTF8;
}
static int japanese_lead(u8 b) {
    return (b >= 0x81 && b <= 0x9f) || (b >= 0xe0 && b <= 0xfc);
}
static int dbcs_lead(u32 page, u8 b) {
    page = page_number(page);
    if (!installed_page(page))
        return error(87);
    return page == Japanese && japanese_lead(b);
}
static int page_info(unsigned id, const u64 *a) {
    unsigned ex = id != ApiGetCPInfo, wide = id == ApiGetCPInfoExW;
    u32 page = page_number(a[0]);
    u64 ptr = a[1 + ex];
    if (!ptr)
        return error(87);
    if (!installed_page(page) || (ex && page != UTF8 && (u32)a[1])) {
        if (id == ApiGetCPInfoExA)
            memset(access_at(ptr, 284, W), 0, 284);
        return error(installed_page(page) ? 1004 : 87);
    }
    int sjis = page == Japanese;
    u8 *info = access_at(ptr, ex ? (wide ? 544 : 284) : 20, W);
    encode(info, 4, sjis ? 2 : 4);
    encode(info + 4, 2, '?');
    memset(info + 6, 0, 12);
    if (sjis) {
        info[6] = 0x81;
        info[7] = 0x9f;
        info[8] = 0xe0;
        info[9] = 0xfc;
    }
    if (!ex)
        return 1;
    static int label_loaded;
    if (!label_loaded) {
        last_error = 0;
        label_loaded = 1;
    }
    encode(info + 18, 2, sjis ? 0x30fb : 0xfffd);
    encode(info + 20, 4, page);
    // This is our own display label. Enumerate the page by its identifier.
    const u16 *label = sjis ? u"932 (日本語 シフト JIS)" : u"65001 (Unicode UTF-8)";
    unsigned off = 24;
    for (unsigned i = 0;; i++) {
        if (wide) {
            encode(info + off, 2, label[i]);
            off += 2;
        } else
            off += encode_sjis(label[i], info + off);
        if (!label[i])
            break;
    }
    return 1;
}
// Windows character navigation works on UTF-16 units and a set of marks.
// It is not a grapheme iterator. In particular the high surrogate is
// skipped after a base even if its low surrogate follows.
static int navigation_mark(u16 c) {
    return (c >= 0x300 && c <= 0x36f) || (c >= 0x483 && c <= 0x489) || (c >= 0x5b0 && c <= 0x5bd) ||
           (c >= 0x1dc0 && c <= 0x1dff) || (c >= 0x20d0 && c <= 0x20f0) || c == 0x3099 ||
           c == 0x309a || (c >= 0xd800 && c <= 0xdbff) || (c >= 0xfe00 && c <= 0xfe0f) ||
           (c >= 0xfe20 && c <= 0xfe2f);
}
static u64 wide_step(u64 at, u64 start, int prev) {
    if (prev && (at <= start || at - start < 2))
        return start;
    for (unsigned i = 0; i < ConversionLimit; ++i) {
        at = prev ? at - 2 : at + 2;
        if (prev && at - start < 2)
            return start;
        if (!navigation_mark(load(at, 2)))
            return at;
    }
    fail("UTF-16 mark traversal quota", at);
}
static u64 step_character(unsigned id, const u64 *a) {
    int prev = id == ApiCharPrevA || id == ApiCharPrevExA || id == ApiCharPrevW;
    int ex = id == ApiCharNextExA || id == ApiCharPrevExA;
    int wide = id == ApiCharNextW || id == ApiCharPrevW;
    u32 page = ex ? page_number((u16)a[0]) : profile.ansi;
    u64 start = a[ex], at = a[ex + prev];
    // The reserved Ex flags do not change the step. Unknown pages fail
    // the lead-byte check, so advance by a single byte with error 87.
    if (ex && !installed_page(page))
        last_error = 87;
    if (!prev) {
        u32 c = load(at, wide ? 2 : 1);
        if (!c)
            return at;
        if (wide)
            return wide_step(at, start, 0);
        return at + 1 + (page == Japanese && japanese_lead(c) && load(at + 1, 1));
    }
    if (at <= start)
        return start;
    if (wide)
        return wide_step(at, start, 1);
    // A trail byte can itself be a valid lead byte. Pair the consecutive
    // leads *before* at[-1] from the left, without crossing the start.
    unsigned count = 0;
    if (page == Japanese) {
        while (at - start >= 2u + count && japanese_lead(load(at - 2 - count, 1))) {
            if (++count == ConversionLimit)
                fail("DBCS traversal quota", count);
        }
    }
    return at - 1 - (count & 1);
}
