// An ACCEL is six bytes in memory. An RT_ACCELERATOR row is eight
// bytes, has a 16-bit flags word and terminates the list with bit 7.
enum {
    AccelVirtual = 1,
    AccelShift = 4,
    AccelControl = 8,
    AccelAlt = 16,
    AccelEnd = 128,
    AccelLimit = 128,
    InvalidAccel = 1403
};
typedef struct {
    unsigned flags, key, command;
} KeyBinding;
typedef struct {
    u64 handle, source;
    unsigned count, references;
    KeyBinding entries[AccelLimit];
} KeyTable;
static KeyTable key_tables[16];
static unsigned table_serial;
static KeyTable *key_table(u64 token) {
    if (token)
        for (unsigned i = 0; i < sizeof key_tables / sizeof *key_tables; i++)
            if (key_tables[i].handle == token)
                return key_tables + i;
    return 0;
}
static int ansi_key(u32 key, u32 *converted) {
    unsigned count = key > 255 ? 2 : 1, used = 0;
    u8 text[2] = {count == 2 ? key >> 8 : key, key};
    u32 result = decode_sjis(text, count, &used);
    if (used != count || result > 65535)
        return error(1113);
    *converted = result;
    return 1;
}
static u64 create_table(const u8 *src, unsigned count, u64 source, int ansi) {
    KeyTable *t = 0;
    for (unsigned i = 0; i < sizeof key_tables / sizeof *key_tables; i++) {
        KeyTable *entry = key_tables + i;
        if (entry->handle && source && entry->source == source) {
            if (entry->references == ~0u)
                return error(8);
            entry->references++;
            return entry->handle;
        }
        if (!t && !entry->handle)
            t = entry;
    }
    if (!t || table_serial >= 0xffff || count > AccelLimit)
        return error(8);
    if (!count)
        return error(87);
    // No handle is published before the complete array has been decoded.
    for (unsigned i = 0; i < count; i++, src += source ? 8 : 6) {
        u32 flags = decode(src, source ? 2 : 1), key = decode(src + 2, 2);
        if (source && !!(flags & AccelEnd) != (i + 1 == count))
            return error(13);
        if (flags & ~(31u | AccelEnd))
            return error(50);
        if (ansi && !(flags & AccelVirtual) && !ansi_key(key, &key))
            return 0;
        t->entries[i] = (KeyBinding){flags & 31, key, decode(src + 4, 2)};
    }
    t->source = source;
    t->count = count;
    t->references = 1;
    t->handle = 0x2e000000u | (++table_serial << 4) | process_slot();
    return t->handle;
}
static u64 copy_table(KeyTable *t, u64 dst, int capacity, int ansi) {
    if (!dst)
        return t->count;
    if (capacity < 0)
        return error(87);
    unsigned n = (unsigned)capacity < t->count ? (unsigned)capacity : t->count;
    if (!n)
        return 0;
    u8 *out = access_at(dst, n * 6, W);
    for (unsigned i = 0; i < n; i++, out += 6) {
        KeyBinding b = t->entries[i];
        if (ansi && !(b.flags & AccelVirtual)) {
            u8 text[2];
            unsigned bytes = encode_sjis(b.key, text);
            if (!bytes)
                return error(1113);
            b.key = bytes == 1 ? text[0] : ((u32)text[0] << 8) | text[1];
        }
        out[0] = b.flags;
        out[1] = 0;
        encode(out + 2, 2, b.key);
        encode(out + 4, 2, b.command);
    }
    return n;
}
