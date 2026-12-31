// Offsets in the engine use UTF-16 code units. Both attributes and
// boundaries in the narrow API use CP932 byte positions, including
// the second byte of a double-byte character.
static unsigned ime_index(const u16 *text, unsigned units, int ansi) {
    if (!ansi)
        return units;
    u8 bytes[2 * KanaLimit];
    return ime_bytes(text, units, 1, bytes);
}
// Return a one-based target so zero can represent an unmarked reading.
static int ime_attribute_target(const KanaPhrase *p, int reading, int ansi, u64 address,
                                unsigned bytes, unsigned *selected) {
    const u16 *text = reading ? p->reading : p->text;
    const u8 *edge = reading ? p->from : p->to;
    if (!address || bytes != ime_index(text, edge[p->count], ansi))
        return error(87);
    const u8 *values = access_at(address, bytes, R);
    unsigned at = 0, target = 0;
    for (unsigned j = 0; j < p->count; j++) {
        unsigned length = ime_index(text + edge[j], edge[j + 1] - edge[j], ansi);
        u8 attr = values[at];
        if (attr == (p->converted ? 1 : 3)) {
            if (target)
                return error(87);
            target = j + 1;
        } else if (attr != (p->converted ? 2 : 0))
            return error(87);
        for (unsigned k = 0; k < length; k++)
            if (values[at++] != attr)
                return error(87);
    }
    if (!target && p->converted)
        return error(87);
    *selected = target;
    return 1;
}
static int ime_set_attributes(ImeState *ic, const u64 *a, int ansi) {
    KanaPhrase *p = &ic->composition;
    if (!p->count || (!a[2] && !a[4]) || (!a[2] && (u32)a[3]) || (!a[4] && (u32)a[5]))
        return error(87);
    unsigned text = 0, read = 0;
    if (a[2] && !ime_attribute_target(p, 0, ansi, a[2], a[3], &text))
        return 0;
    if (a[4] && !ime_attribute_target(p, 1, ansi, a[4], a[5], &read))
        return 0;
    if (a[2] && a[4] && text != read)
        return error(87);
    unsigned selected = a[2] ? text : read;
    if (selected == (p->converted ? p->target + 1 : p->input_target))
        return 1;
    if (!ime_room(1 + ic->visible))
        return 0;
    if (p->converted)
        p->target = selected - 1;
    else
        p->input_target = selected;
    if (ic->visible)
        ime_notice(ic, ChangedChoices);
    return post(ime_window(ic), ImeComposition, 0,
                CompAttributes | ReadAttributesIme | CursorPosition);
}
// Match an array of DWORD offsets against a complete snapshot. The
// offsets need not be evenly spaced and the application can change
// only one edge of the active clause. Edge zero is never movable.
static int ime_boundary(const KanaPhrase *p, int reading, int ansi, u64 address, unsigned bytes,
                        unsigned *edge, unsigned *position) {
    if (!address || bytes != (p->count + 1) * 4)
        return error(87);
    const u8 *data = access_at(address, bytes, R);
    const u8 *cuts = reading ? p->from : p->to;
    const u16 *text = reading ? p->reading : p->text;
    unsigned indices[KanaLimit + 1] = {0};
    for (unsigned k = 0; k < cuts[p->count]; k++)
        indices[k + 1] = indices[k] + ime_index(text + k, 1, ansi);
    *edge = 0;
    for (unsigned j = 0; j <= p->count; j++) {
        unsigned v = decode(data + 4 * j, 4);
        if (indices[cuts[j]] == v)
            continue;
        if (!j || j == p->count || *edge || (j != p->target && j != p->target + 1))
            return error(87);
        unsigned k = cuts[j - 1] + 1;
        while (k < cuts[j + 1] && indices[k] != v)
            k++;
        if (k == cuts[j + 1])
            return error(87);
        *position = k;
        *edge = j;
    }
    return 1;
}
static int ime_set_boundaries(ImeState *ic, const u64 *a, int ansi) {
    const KanaPhrase *p = &ic->composition;
    if (!p->converted)
        return error(50);
    if ((!a[2] && !a[4]) || (!a[2] && (u32)a[3]) || (!a[4] && (u32)a[5]))
        return error(87);
    unsigned j = 0, at = 0;
    if (a[4]) {
        if (!ime_boundary(p, 1, ansi, a[4], a[5], &j, &at))
            return 0;
    } else {
        if (!ime_boundary(p, 0, ansi, a[2], a[3], &j, &at))
            return 0;
        // Without a reading, only one-to-one spans can be moved.
        if (j) {
            unsigned i = at < p->to[j] ? j - 1 : j;
            if (p->to[i + 1] - p->to[i] != p->from[i + 1] - p->from[i])
                return error(50);
            at = p->from[i] + (at - p->to[i]);
        }
    }
    KanaPhrase next = *p;
    if (j) {
        next.from[j] = at;
        next.choice[j - 1] = next.choice[j] = 1;
        kana_render(&next);
    }
    // Re-conversion may change every following display offset.
    // When the application supplies both arrays, require agreement.
    if (a[2]) {
        unsigned mismatch, unused;
        if (!ime_boundary(&next, 0, ansi, a[2], a[3], &mismatch, &unused))
            return 0;
        if (mismatch)
            return error(87);
    }
    if (!j)
        return 1;
    if (!ime_room(2))
        return 0;
    KanaPhrase old = *p;
    ic->composition = next;
    return ime_update(ic, &old);
}
