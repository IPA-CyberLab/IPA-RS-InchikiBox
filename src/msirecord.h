// MSIHANDLE is a DWORD on both Windows targets. Keep sparse fields and
// text separate from the guest heap so a crafted pointer cannot overwrite
// another record or a stream's lifetime information.
enum {
    MsiHandles = 64,
    MsiCells = 256,
    MsiStringMax = 4096,
    MsiChars = 32768,
    MsiRecord = 1,
    MsiNull = 0x80000000u,
    MsiStart = 0x35000000,
    MsiStop = 0x36000000
};
typedef struct {
    u32 token, kind, thread, count;
} MsiObject;
typedef struct {
    u32 record, field, integer, offset, length;
} MsiCell;
static struct {
    u32 issued, used;
    MsiObject handles[MsiHandles];
    MsiCell cells[MsiCells];
    u16 pool[MsiChars], scratch[MsiStringMax];
} msi;
static MsiObject *msi_lookup(u32 handle) {
    if (handle >= MsiStart && handle < MsiStop) {
        MsiObject *o = &msi.handles[(handle - MsiStart) % MsiHandles];
        if (o->token == handle)
            return o;
    }
    return 0;
}
static MsiObject *msi_create(u32 kind, u32 count) {
    if (msi.issued >= (MsiStop - MsiStart) / MsiHandles)
        return 0;
    for (unsigned i = 0; i < MsiHandles; i++) {
        MsiObject *o = &msi.handles[i];
        if (!o->token) {
            *o = (MsiObject){MsiStart + MsiHandles * msi.issued++ + i, kind, running, count};
            return o;
        }
    }
    return 0;
}
static MsiCell *msi_cell(u32 record, u32 field) {
    for (unsigned i = 0; i < MsiCells; ++i) {
        MsiCell *p = msi.cells + i;
        if (p->record == record && p->field == field)
            return p;
    }
    return 0;
}
static void msi_remove(MsiCell *p) {
    unsigned n = p->length;
    if (n) {
        unsigned start = p->offset;
        msi.used -= n;
        memmove(msi.pool + start, msi.pool + start + n, (msi.used - start) * 2);
        for (unsigned i = 0; i < MsiCells; i++)
            if (msi.cells[i].length && msi.cells[i].offset > start)
                msi.cells[i].offset -= n;
        memset(msi.pool + msi.used, 0, 2 * n);
    }
    *p = (MsiCell){0};
}
static void msi_clear(MsiObject *o) {
    for (unsigned i = 0; i < MsiCells; ++i)
        if (msi.cells[i].record == o->token)
            msi_remove(msi.cells + i);
}
static void msi_release(MsiObject *o) {
    msi_clear(o);
    *o = (MsiObject){0};
}
static u32 msi_put(MsiObject *o, u32 index, u32 integer, const u16 *text, unsigned n) {
    if (index > o->count)
        return 87;
    MsiCell *p = msi_cell(o->token, index);
    if (!n && integer == MsiNull) {
        if (p)
            msi_remove(p);
        return 0;
    }
    if (n > MsiChars - msi.used + (p ? p->length : 0))
        return 8;
    if (!p)
        p = msi_cell(0, 0);
    if (!p)
        return 8;
    if (p->record)
        msi_remove(p);
    *p = (MsiCell){o->token, index, integer, msi.used, n};
    if (n) {
        memcpy(msi.pool + msi.used, text, 2 * n);
        msi.used += n;
    }
    return 0;
}
static u32 msi_integer(const MsiCell *p) {
    if (!p)
        return MsiNull;
    if (!p->length)
        return p->integer;
    const u16 *s = msi.pool + p->offset;
    int negative = *s == '-';
    unsigned i = negative;
    if (i == p->length)
        return MsiNull;
    u32 n = 0;
    for (; i < p->length; i++) {
        u32 digit = s[i] - '0';
        if (digit > 9 || n > (0x7fffffffu - digit) / 10)
            return MsiNull;
        n = n * 10 + digit;
    }
    return negative ? 0u - n : n;
}
static unsigned msi_text(const MsiCell *p, u16 *dest, unsigned cap) {
    if (!p)
        return 0;
    if (p->length) {
        if (p->length <= cap)
            memcpy(dest, msi.pool + p->offset, 2 * p->length);
        return p->length;
    }
    u16 rev[12];
    int neg = (int)p->integer < 0;
    u32 x = neg ? 0u - p->integer : p->integer, n = 0;
    do {
        rev[n++] = '0' + x % 10;
        x /= 10;
    } while (x);
    if (neg)
        rev[n++] = '-';
    if (n <= cap)
        for (unsigned i = 0; i < n; i++)
            dest[i] = rev[n - 1 - i];
    return n;
}
static u32 msi_read_text(u64 addr, int wide, unsigned *count) {
    *count = 0;
    if (!addr)
        return 0;
    for (;;) {
        unsigned c = load(addr, wide ? 2 : 1);
        if (!c)
            return 0;
        if (*count == MsiStringMax)
            return 8;
        if (wide)
            addr += 2;
        else {
            u8 bytes[2] = {c, 0};
            if ((c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc))
                bytes[1] = load(addr + 1, 1);
            unsigned used;
            c = decode_sjis(bytes, 2, &used);
            if (c == ~0u)
                return 1113;
            addr += used;
        }
        msi.scratch[(*count)++] = c;
    }
}
// The returned count always excludes the terminator. ANSI is the
// Japanese process code page; a short output never splits a CP932 pair.
static u32 msi_copy_text(const u16 *text, unsigned length, int wide, u64 out, u64 size) {
    if (!size)
        return 87;
    unsigned capacity = load(size, 4);
    u32 n = 0, written = 0;
    if (wide) {
        n = length;
        if (out && capacity) {
            written = length < capacity ? length : capacity - 1;
            u8 *p = access_at(out, 2 * (written + 1), W);
            memcpy(p, text, 2 * written);
            encode(p + 2 * written, 2, 0);
        }
    } else {
        for (unsigned i = 0; i < length; ++i) {
            u8 pair[2] = {0};
            unsigned bytes = encode_sjis(text[i], pair);
            if (!bytes) {
                pair[0] = '?';
                bytes = 1;
            }
            if (out && n + bytes < capacity) {
                memcpy(access_at(out + n, bytes, W), pair, bytes);
                written += bytes;
            }
            n += bytes;
        }
        if (capacity && out)
            save(out + written, 1, 0);
    }
    save(size, 4, n);
    return out && n >= capacity && n ? 234 : 0;
}
// With no installation handle only numeric record references are expanded.
// Unsupported property/file/component expansion needs an installation.
static u32 msi_format(const MsiObject *o, int wide, u64 dest, u64 size) {
    const MsiCell *format = msi_cell(o->token, 0);
    if (!format || !format->length)
        return 50;
    const u16 *s = msi.pool + format->offset;
    unsigned n = 0;
    for (unsigned i = 0; i < format->length;) {
        if (s[i] == '[' && i + 1 < format->length && s[i + 1] >= '0' && s[i + 1] <= '9') {
            unsigned j = i + 1, field = 0;
            while (j < format->length && s[j] >= '0' && s[j] <= '9') {
                if (field <= 65535)
                    field = 10 * field + s[j] - '0';
                j++;
            }
            if (j < format->length && s[j] == ']' && field) {
                unsigned len =
                    msi_text(msi_cell(o->token, field), msi.scratch + n, MsiStringMax - n);
                if (len > MsiStringMax - n)
                    return 8;
                n += len;
                i = j + 1;
                continue;
            }
        }
        if (n == MsiStringMax)
            return 8;
        msi.scratch[n++] = s[i++];
    }
    return msi_copy_text(msi.scratch, n, wide, dest, size);
}
