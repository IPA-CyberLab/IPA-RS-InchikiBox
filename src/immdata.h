// The conversion engine keeps UTF-16 offsets. A DBCS interface measures
// positions in bytes, and repeats the attribute on both bytes of a kanji.
static unsigned ime_bytes(const u16 *s, unsigned n, int ansi, u8 *out) {
    unsigned size = 0;
    for (unsigned i = 0; i < n; i++) {
        if (ansi) {
            unsigned width = encode_sjis(s[i], out + size);
            if (!width)
                fail("unrepresentable IME character", s[i]);
            size += width;
        } else {
            encode(out + size, 2, s[i]);
            size += 2;
        }
    }
    return size;
}
static u32 ime_data(ImeState *ic, const u64 *a, int ansi) {
    unsigned field = a[1], capacity = a[3];
    int result = field == ResultRead || field == ResultReadClauses || field == ResultString ||
                 field == ResultClauses;
    int raw = field == ReadString || field == ReadAttributesIme || field == ReadClauses ||
              field == ResultRead || field == ResultReadClauses;
    const KanaPhrase *p = result ? &ic->result : &ic->composition;
    const u16 *text = raw ? p->reading : p->text;
    const u8 *offsets = raw ? p->from : p->to;
    unsigned total = offsets[p->count];
    u8 data[(KanaLimit + 1) * 4];
    if (field == CursorPosition || field == DeltaStart) {
        unsigned caret = p->converted ? offsets[p->target + 1] : total;
        unsigned pos = field == DeltaStart ? ic->delta : caret;
        return ansi ? ime_bytes(text, pos, 1, data) : pos;
    }
    if (!total)
        return 0xffffffffu; // IMM_ERROR_NODATA
    unsigned n = 0;
    switch (field) {
    case CompString:
    case ReadString:
    case ResultString:
    case ResultRead:
        n = ime_bytes(text, total, ansi, data);
        break;
    case ReadAttributesIme:
    case CompAttributes:
    case ReadClauses:
    case CompClauses:
    case ResultReadClauses:
    case ResultClauses: {
        int attributes = field == CompAttributes || field == ReadAttributesIme;
        unsigned index = 0;
        for (unsigned j = 0; j < p->count; j++) {
            unsigned start = offsets[j], length = offsets[j + 1] - start;
            u8 bytes[2 * KanaLimit];
            if (ansi)
                length = ime_bytes(text + start, length, 1, bytes);
            if (attributes) {
                unsigned value =
                    p->converted ? (j == p->target ? 1 : 2) : (j + 1 == p->input_target ? 3 : 0);
                memset(data + index, value, length);
            } else
                encode(data + 4 * j, 4, index);
            index += length;
        }
        if (attributes)
            n = index;
        else {
            encode(data + p->count * 4, 4, index);
            n = 4 * (p->count + 1);
        }
        break;
    }
    default:
        fail("unsupported composition data", field);
    }
    if (!capacity)
        return n;
    if (capacity < n || !a[2])
        return 0xfffffffeu;
    memcpy(access_at(a[2], n, W), data, n);
    return n;
}
// One visible list for the targeted clause. All offsets are measured in
// bytes from dwSize, including in the W form. Strings include a final NUL.
static unsigned ime_list(ImeState *ic, const u64 *a, int ansi, int count_only) {
    if (count_only && !a[1])
        return error(87);
    if (!count_only && (u32)a[1])
        return error(87);
    if (!ic->visible) {
        if (count_only)
            save(a[1], 4, 0);
        return 0;
    }
    KanaCandidates list;
    kana_candidates(&ic->composition, &list);
    if (!list.count)
        fail("empty visible candidate list", 0);
    u8 data[24 + KanaAlternatives * (4 + 2 * (KanaLimit + 1))] = {0};
    unsigned n = 24 + 4 * list.count;
    encode(data + 4, 4, 1); // IME_CAND_READ
    encode(data + 8, 4, list.count);
    encode(data + 12, 4, list.selected);
    encode(data + 20, 4, list.count);
    for (unsigned i = 0; i < list.count; i++) {
        encode(data + 24 + 4 * i, 4, n);
        n += ime_bytes(list.text[i], list.length[i], ansi, data + n);
        n += ansi ? 1 : 2;
    }
    encode(data, 4, n);
    if (count_only)
        save(a[1], 4, 1);
    else if ((u32)a[3]) {
        if ((u32)a[3] < n)
            return error(122);
        if (!a[2])
            return error(87);
        memcpy(access_at(a[2], n, W), data, n);
    }
    return n;
}
