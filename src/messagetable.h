// RT_MESSAGETABLE. The PE loader already bounded the resource directory;
// the nested block offsets and the entries need their own validation.
enum { FormatUnits = 4096, MessageMissing = 317 };
typedef struct {
    u16 text[FormatUnits];
    unsigned used;
} MessageText;
static u32 table_text(const u8 *data, unsigned bytes, u32 id, MessageText *dest) {
    if (bytes < 4)
        return 13;
    unsigned blocks = decode(data, 4);
    if (!blocks || blocks > (bytes - 4) / 12 || blocks > 1024)
        return 13;
    u64 previous = 0;
    unsigned end = 4 + 12 * blocks;
    const u8 *found = 0;
    for (unsigned i = 0; i < blocks; i++) {
        const u8 *desc = data + 4 + 12 * i;
        u32 first = decode(desc, 4), last = decode(desc + 4, 4), at = decode(desc + 8, 4);
        if (last < first || first < previous || at < end || at > bytes || (at & 3) ||
            (u64)last - first + 1 > (bytes - at) / 4)
            return 13;
        previous = (u64)last + 1;
        for (u64 value = first; value <= last; value++) {
            if (bytes - at < 4)
                return 13;
            const u8 *entry = data + at;
            unsigned n = decode(entry, 2), flags = decode(entry + 2, 2);
            if (n < 5 || (n & 3) || n > bytes - at || flags > 1)
                return 13;
            if (value == id)
                found = entry;
            at += n;
        }
        end = at;
    }
    if (!found)
        return MessageMissing;
    unsigned n = decode(found, 2), wide = decode(found + 2, 2);
    dest->used = 0;
    for (unsigned i = 4; i < n;) {
        unsigned c, step;
        if (wide) {
            c = decode(found + i, 2);
            step = 2;
        } else {
            c = decode_sjis(found + i, n - i, &step);
            if (c > 0xffff)
                return 1113;
        }
        if (!c)
            return 0;
        if (dest->used == FormatUnits)
            return 234;
        dest->text[dest->used++] = c;
        i += step;
    }
    return 13;
}
