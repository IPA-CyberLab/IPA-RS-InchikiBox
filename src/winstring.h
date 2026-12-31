// Windows Runtime strings are counted in UTF-16 code units. A managed
// string lives in the bounded guest arena, but its size and reference
// count are worker metadata. Fast-pass headers contain guest values only.
enum {
    HsPrefix = 8,
    HsHeader = 24,
    HsTerminator = 0x80000017u,
    HsInvalid = 0x80070057u,
    HsPointer = 0x80004003u,
    HsMemory = 0x8007000eu,
    HsTooLarge = 0x80080011u,
    HsOverflow = 0x80070216u,
    HsBounds = 0x8000000bu
};
#define HsReferenceTag 0x5245465354520001ull
typedef struct {
    u64 data;
    u32 count;
    Block *owner;
} HStringView;

static HStringView hstr_view(u64 handle) {
    if (!handle)
        return (HStringView){0};
    Block *b = by_handle(handle);
    if (b && b->kind == WinString)
        return (HStringView){handle + HsPrefix, (b->size - HsPrefix - 2) / 2, b};
    // A reference may live on a caller's stack or in its own allocation.
    // Treat a header as untrusted even when the guest uses our format.
    const u8 *header = access_at(handle, HsHeader, R);
    u64 data = decode(header + 8, 8);
    u32 n = decode(header + 16, 4);
    if (decode(header, 8) != HsReferenceTag || !data || !n || n > HeapBytes / 2 ||
        decode(header + 20, 4) != ~n)
        fail("invalid HSTRING reference", handle);
    const u8 *s = access_at(data, 2 * n + 2, R);
    if (decode(s + 2 * n, 2))
        fail("unterminated HSTRING reference", handle);
    return (HStringView){data, n, 0};
}
static u32 hstr_out(u64 result, u64 value, u32 status) {
    if (!result)
        return HsInvalid;
    save(result, 8, value);
    return status;
}
static u32 hstr_allocate(u64 units, int mutable, Block **out) {
    if (units > (~0u - HsPrefix - 2) / 2)
        return HsTooLarge;
    Block *b = allocate(HsPrefix + 2 * units + 2, mutable ? WinStringBuffer : WinString);
    if (!b)
        return HsMemory;
    // heap_allocate zeroes the payload, including the terminator.
    b->owned = !mutable;
    b->string_refs = !mutable;
    *out = b;
    return 0;
}
static u32 hstr_copy(HStringView first, HStringView second, u64 result) {
    if (!result)
        return HsInvalid;
    u64 count = (u64)first.count + second.count;
    if (!count || count > ~0u)
        return hstr_out(result, 0, count ? HsInvalid : 0);
    if (count > (~0u - HsPrefix - 2) / 2)
        return hstr_out(result, 0, HsTooLarge);
    if (HsPrefix + count * 2 + 2 > heap_capacity)
        return hstr_out(result, 0, HsMemory);
    // Validate before extending the heap. An allocation must not turn
    // an invalid source into a valid range of newly allocated memory.
    if (first.count)
        access_at(first.data, 2 * first.count, R);
    if (second.count)
        access_at(second.data, 2 * second.count, R);
    Block *b;
    u32 status = hstr_allocate(count, 0, &b);
    if (status)
        return hstr_out(result, 0, status);
    // Allocating can reorder the block table. Read source bytes by
    // guest address, never via a saved Block pointer after allocation.
    u8 *dst = pool + b->offset + HsPrefix;
    if (first.count)
        memcpy(dst, access_at(first.data, 2 * first.count, R), 2 * first.count);
    if (second.count)
        memcpy(dst + 2 * first.count, access_at(second.data, 2 * second.count, R),
               2 * second.count);
    return hstr_out(result, address_of(b), 0);
}
// A retained reference must outlive the caller's header and source.
// The output here is private worker storage, never a guest address.
static u32 hstr_retain(HStringView text, u64 *out) {
    *out = 0;
    if (!text.count)
        return 0;
    if (text.owner) {
        if (text.owner->string_refs == ~0u)
            return HsMemory;
        text.owner->string_refs++;
        *out = address_of(text.owner);
        return 0;
    }
    const u8 *src = access_at(text.data, 2 * text.count, R);
    Block *b;
    u32 status = hstr_allocate(text.count, 0, &b);
    if (status)
        return status;
    memcpy(pool + b->offset + HsPrefix, src, 2 * text.count);
    *out = address_of(b);
    return 0;
}
static void hstr_release(HStringView text) {
    if (text.owner && !--text.owner->string_refs)
        discard(text.owner);
}
static u32 hstr_duplicate(HStringView text, u64 result) {
    if (!result)
        return HsInvalid;
    u64 copy;
    u32 status = hstr_retain(text, &copy);
    return hstr_out(result, copy, status);
}
static u32 hstr_create(const u64 *a, int reference) {
    u64 result = a[reference ? 3 : 2];
    u32 n = a[1];
    if (!result || (reference && !a[2]))
        return hstr_out(result, 0, HsInvalid);
    if (!n || !a[0])
        return hstr_out(result, 0, n ? HsPointer : 0);
    if (!reference)
        return hstr_copy((HStringView){a[0], n, 0}, (HStringView){0}, result);
    if (n > HeapBytes / 2)
        return hstr_out(result, 0, HsMemory);
    const u8 *source = access_at(a[0], 2 * n + 2, R);
    if (decode(source + 2 * n, 2))
        return hstr_out(result, 0, HsTerminator);
    u8 *header = access_at(a[2], HsHeader, W);
    encode(header, 8, HsReferenceTag);
    encode(header + 8, 8, a[0]);
    encode(header + 16, 4, n);
    encode(header + 20, 4, ~n);
    return hstr_out(result, a[2], 0);
}
static u32 hstr_buffer(unsigned id, const u64 *a) {
    if (id == ApiWindowsPreallocateStringBuffer) {
        if (!a[1] || !a[2])
            return HsPointer;
        Block *b = 0;
        u32 n = a[0];
        // Even an empty preallocation has an independent lifetime.
        u32 status = hstr_allocate(n, 1, &b);
        save(a[1], 8, b ? address_of(b) + HsPrefix : 0);
        return hstr_out(a[2], b ? address_of(b) : 0, status);
    }
    Block *b = a[0] ? by_handle(a[0]) : 0;
    if (id == ApiWindowsDeleteStringBuffer) {
        // The null handle denotes no outstanding buffer on the reference system.
        if (!a[0])
            return 0;
        if (!b || b->kind != WinStringBuffer)
            return HsInvalid;
        discard(b);
        return 0;
    }
    if (!a[1])
        return HsPointer;
    if (!a[0])
        return hstr_out(a[1], 0, 0);
    if (!b || b->kind != WinStringBuffer || decode(pool + b->offset + b->size - 2, 2))
        return hstr_out(a[1], 0, HsInvalid);
    if (b->size == HsPrefix + 2) {
        discard(b);
        return hstr_out(a[1], 0, 0);
    }
    b->kind = WinString;
    b->owned = 1;
    b->string_refs = 1;
    return hstr_out(a[1], a[0], 0);
}
static u32 hstr_slice(HStringView s, u32 start, u32 n, u64 result) {
    if (!result)
        return HsInvalid;
    // A bad starting position takes precedence over a length overflow.
    if (start > s.count)
        return hstr_out(result, 0, HsBounds);
    if (n > ~0u - start)
        return hstr_out(result, 0, HsOverflow);
    if (start + n > s.count)
        return hstr_out(result, 0, HsBounds);
    if (n == s.count)
        return hstr_duplicate(s, result);
    return hstr_copy((HStringView){s.data + 2 * start, n, 0}, (HStringView){0}, result);
}
static int hstr_compare(HStringView a, HStringView b) {
    unsigned count = a.count < b.count ? a.count : b.count;
    if (count && a.data != b.data) {
        const u8 *x = access_at(a.data, 2 * count, R);
        const u8 *y = access_at(b.data, 2 * count, R);
        for (unsigned i = 0; i < count; ++i) {
            unsigned l = decode(x + 2 * i, 2), r = decode(y + 2 * i, 2);
            if (l != r)
                return l < r ? -1 : 1;
        }
    }
    return (a.count > b.count) - (a.count < b.count);
}
// The worker's NLS scratch has no other user during a synchronous
// string operation. A set of UTF-16 units fits in 8192 bytes, including
// U+0000 and surrogates. The input can contain repeated trim characters.
static u32 hstr_trim(HStringView text, HStringView chars, int start, u64 result) {
    if (!result || !chars.count)
        return hstr_out(result, 0, HsInvalid);
    if (!text.count)
        return hstr_out(result, 0, 0);
    u8 *set = nls_work.bytes;
    memset(set, 0, 65536 / 8);
    const u8 *units = access_at(chars.data, 2 * chars.count, R);
    for (u32 i = 0; i < chars.count; ++i) {
        u16 c = decode(units + 2 * i, 2);
        set[c / 8] |= 1u << (c & 7);
    }
    const u8 *source = access_at(text.data, 2 * text.count, R);
    u32 trimmed = 0;
    while (trimmed < text.count) {
        u32 index = start ? trimmed : text.count - 1 - trimmed;
        u16 c = decode(source + 2 * index, 2);
        if (!(set[c / 8] & (1u << (c & 7))))
            break;
        ++trimmed;
    }
    return hstr_slice(text, start ? trimmed : 0, text.count - trimmed, result);
}

// Count once before allocating. The second scan checks the reserved
// size on every append since a reference can point into a shared view.
static u64 hstr_replace_pass(const u8 *data, u32 n, const SearchUnit *pattern, u32 m,
                             const u8 *replacement, u32 units, u8 *out, u64 limit) {
    u32 from = 0, k = 0;
    u64 used = 0;
    for (u32 i = 0; i < n; i++) {
        k = ordinal_step(pattern, k, decode(data + 2 * i, 2));
        if (k != m)
            continue;
        u32 leading = i + 1 - m - from;
        if (used + leading + units > limit)
            return limit + 1;
        if (out && leading)
            memcpy(out + 2 * used, data + 2 * from, 2 * leading);
        used += leading;
        if (out && units)
            memcpy(out + 2 * used, replacement, 2 * units);
        used += units;
        k = 0; // Count only non-overlapping occurrences.
        from = i + 1;
    }
    if (used + n - from > limit)
        return limit + 1;
    if (out && n != from)
        memcpy(out + 2 * used, data + 2 * from, 2 * (n - from));
    return used + n - from;
}
static u32 hstr_replace(HStringView text, HStringView old, HStringView replacement, u64 result) {
    if (!result || !old.count)
        return hstr_out(result, 0, HsInvalid);
    if (old.count > text.count)
        return hstr_duplicate(text, result);
    if (old.count > ConversionLimit)
        return hstr_out(result, 0, HsMemory);
    const u8 *data = access_at(text.data, 2 * text.count, R);
    const u8 *match = access_at(old.data, 2 * old.count, R);
    const u8 *bytes = replacement.count ? access_at(replacement.data, 2 * replacement.count, R) : 0;
    SearchUnit *pattern = nls_work.pattern;
    if (!ordinal_pattern(pattern, match, old.count, 0))
        return hstr_out(result, 0, HsInvalid);
    u64 count =
        hstr_replace_pass(data, text.count, pattern, old.count, bytes, replacement.count, 0, ~0u);
    if (!count || count > ~0u)
        return hstr_out(result, 0, count ? HsInvalid : 0);
    Block *b;
    u32 status = hstr_allocate(count, 0, &b);
    if (status)
        return hstr_out(result, 0, status);
    u8 *out = pool + b->offset + HsPrefix;
    if (hstr_replace_pass(data, text.count, pattern, old.count, bytes, replacement.count, out,
                          count) != count) {
        discard(b);
        return hstr_out(result, 0, HsInvalid);
    }
    return hstr_out(result, address_of(b), 0);
}
static u64 win_string_api(unsigned id, const u64 *a) {
    if (id == ApiWindowsCreateString || id == ApiWindowsCreateStringReference)
        return hstr_create(a, id == ApiWindowsCreateStringReference);
    if (id == ApiWindowsPreallocateStringBuffer || id == ApiWindowsPromoteStringBuffer ||
        id == ApiWindowsDeleteStringBuffer)
        return hstr_buffer(id, a);
    HStringView s = hstr_view(a[0]);
    switch (id) {
    case ApiWindowsGetStringLen:
        return s.count;
    case ApiWindowsIsStringEmpty:
        return !s.count;
    case ApiWindowsGetStringRawBuffer:
        if (a[1])
            save(a[1], 4, s.count);
        // A stable empty UTF-16 string in the read-only padding of
        // our synthetic module header. It needs no heap allocation.
        return s.data ? s.data : systems[ComBase].va + Page - 2;
    case ApiWindowsStringHasEmbeddedNull: {
        if (!a[1])
            return HsInvalid;
        const u8 *data = s.count ? access_at(s.data, s.count * 2, R) : 0;
        unsigned i = 0;
        while (i < s.count && decode(data + 2 * i, 2))
            i++;
        save(a[1], 4, i != s.count);
        return 0;
    }
    case ApiWindowsCompareStringOrdinal:
        if (!a[2])
            return HsInvalid;
        save(a[2], 4, (u32)hstr_compare(s, hstr_view(a[1])));
        return 0;
    case ApiWindowsDuplicateString:
        return hstr_duplicate(s, a[1]);
    case ApiWindowsDeleteString:
        hstr_release(s);
        return 0;
    case ApiWindowsConcatString: {
        HStringView second = hstr_view(a[1]);
        if (!s.count || !second.count)
            return hstr_duplicate(s.count ? s : second, a[2]);
        return hstr_copy(s, second, a[2]);
    }
    case ApiWindowsTrimStringStart:
    case ApiWindowsTrimStringEnd:
        return hstr_trim(s, hstr_view(a[1]), id == ApiWindowsTrimStringStart, a[2]);
    case ApiWindowsReplaceString:
        return hstr_replace(s, hstr_view(a[1]), hstr_view(a[2]), a[3]);
    case ApiWindowsSubstring: {
        u32 start = a[1];
        return hstr_slice(s, start, start <= s.count ? s.count - start : 0, a[2]);
    }
    case ApiWindowsSubstringWithSpecifiedLength:
        return hstr_slice(s, a[1], a[2], a[3]);
    default:
        fail("Windows Runtime string API", id);
    }
}
#undef HsReferenceTag
