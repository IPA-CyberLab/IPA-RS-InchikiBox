// The public lengths count bytes in both forms. Stage the two fields
// independently and resolve an omitted field only after both validate.
// Limit reads to enough bytes for KanaLimit complete units. On the A
// path the last byte of a DBCS character must also be in the caller's span.
static int ime_field(u16 *out, unsigned *units, u64 address, unsigned bytes, int ansi) {
    if (!address || !bytes)
        return (!address && !bytes) || error(87);
    if (!ansi && (bytes & 1))
        return error(87);
    unsigned limit = bytes > 2 * KanaLimit ? 2 * KanaLimit : bytes;
    const u8 *src = access_at(address, limit, R);
    unsigned count = 0;
    for (unsigned i = 0; i < limit && count < KanaLimit;) {
        unsigned width = 2;
        u32 cp = ansi ? decode_sjis(src + i, limit - i, &width) : decode(src + i, 2);
        if (cp > 0xffff || (cp >= 0xd800 && cp <= 0xdfff))
            return error(1113);
        if (!cp && i + width == bytes)
            break;
        if (cp < 32 || cp == 127)
            return error(87);
        // This IME must be able to return byte positions and attributes
        // in CP932 even after a Unicode edit.
        u8 check[2];
        if (!ansi && !encode_sjis(cp, check))
            return error(1113);
        out[count++] = cp;
        i += width;
    }
    *units = count;
    return count != 0 || error(87);
}
#include "immclauses.h"
static u32 ime_set_string(ImeState *ic, const u64 *a, int ansi) {
    u64 target = ime_window(ic);
    if (!target)
        return error(1400);
    if (!ic->open || !ic->mode)
        return error(50);
    switch ((u32)a[1]) {
    case CompAttributes | ReadAttributesIme:
        return ime_set_attributes(ic, a, ansi);
    case CompClauses | ReadClauses:
        return ime_set_boundaries(ic, a, ansi);
    case CompString | ReadString:
        break;
    default:
        return error(50);
    }
    KanaPhrase next = {0};
    unsigned text = 0, read = 0;
    if (!ime_field(next.text, &text, a[2], a[3], ansi) ||
        !ime_field(next.reading, &read, a[4], a[5], ansi))
        return 0;
    if (!text && !read)
        return error(87);
    if (!text) {
        text = read;
        memcpy(next.text, next.reading, 2 * read);
    } else if (!read) {
        read = text;
        memcpy(next.reading, next.text, 2 * text);
    }
    next.count = 1;
    next.from[1] = read;
    next.to[1] = text;
    if (!ime_room(1 + !ic->raw + ic->visible))
        return 0;
    ic->target = target;
    KanaPhrase old = ic->composition;
    if (!ic->raw)
        post(ime_window(ic), ImeStart, 0, 0);
    ic->composition = next;
    ic->prefix = ic->raw = read;
    ic->variant = 0;
    ic->result_window = 0;
    memset(&ic->result, 0, sizeof ic->result);
    return ime_update(ic, &old);
}
