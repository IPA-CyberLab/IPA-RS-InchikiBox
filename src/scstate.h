// A scoped volume may carry a dedicated user-mode service. This is
// configuration only: neither process IDs, handles, running status nor
// authority to open or execute an image survive the broker lifetime.
typedef struct {
    Name name, display, image, description;
    unsigned start, error, bound;
} ScRecord;
static ScRecord saved_service;
enum { ScRecordHeader = 20, ScRecordBytes = ScRecordHeader + 2 + 8 * NameUnits };
static const u8 sc_marker[8] = {'I', 'B', 'S', 'V', 'C', 0, 0, 1};
static int sc_display_name(Name *out, const u8 *p, unsigned bytes) {
    if (!bytes || (bytes & 1) || bytes >= NameUnits * 2)
        return 0;
    for (unsigned i = 0; i < bytes; i += 2) {
        unsigned c = decode(p + i, 2);
        if (c < 32 || c == 127 || (c >= 0xd800 && c < 0xe000))
            return 0;
        out->ch[i / 2] = c;
    }
    out->ch[bytes / 2] = 0;
    return 1;
}
static unsigned save_service_record(u8 *p, unsigned pos) {
    ScRecord *r = &saved_service;
    if (!r->name.ch[0])
        return pos;
    if (!state_scope[0] || pos > SlotBytes - ScRecordBytes)
        fail("service record outside scoped volume", pos);
    u8 *h = p + pos;
    memcpy(h, sc_marker, 8);
    encode(h + 8, 2, r->start);
    encode(h + 10, 2, r->error);
    encode(h + 18, 2, r->bound);
    pos += ScRecordHeader;
    // Version one remains canonical when the description is empty.
    unsigned description = units(&r->description) * 2;
    if (description) {
        if (description >= 2 * NameUnits)
            fail("invalid service description length", description);
        // Count the final zero. A shortened field must not reinterpret
        // a suffix of the description as the next volume record.
        description += 2;
        h[7] = 2;
        encode(p + pos, 2, description);
        pos += 2;
    }
    const Name *field[] = {&r->name, &r->display, &r->image};
    for (unsigned i = 0; i < 3; i++) {
        unsigned n = units(field[i]) * 2;
        if (!n || n >= 2 * NameUnits)
            fail("invalid service field", i);
        encode(h + 12 + i * 2, 2, n);
        memcpy(p + pos, field[i]->ch, n);
        pos += n;
    }
    if (description)
        memcpy(p + pos, r->description.ch, description);
    return pos + description;
}
static unsigned scan_service_record(const u8 *p, unsigned pos, unsigned used) {
    if (pos > used)
        return ~0u;
    if (used - pos < 8 || decode(p + pos, 7) != decode(sc_marker, 7))
        return pos;
    if (!state_scope[0] || used - pos < ScRecordHeader)
        return ~0u;
    const u8 *h = p + pos;
    pos += ScRecordHeader;
    unsigned description = 0;
    if (h[7] == 2) {
        if (used - pos < 2)
            return ~0u;
        description = decode(p + pos, 2);
        if (description < 4 || (description & 1) || description > 2 * NameUnits)
            return ~0u;
        pos += 2;
    } else if (h[7] != 1)
        return ~0u;
    ScRecord r = {.start = decode(h + 8, 2), .error = decode(h + 10, 2)};
    r.bound = decode(h + 18, 2);
    unsigned n = decode(h + 12, 2), d = decode(h + 14, 2), b = decode(h + 16, 2);
    if ((r.start != 2 && r.start != 3) || r.error != 1 || r.bound > 1 ||
        (r.bound && (!archive_capacity || r.start != 2)) || n + d + b + description > used - pos ||
        !parse_units(&r.name, p + pos, n, 0) || !sc_display_name(&r.display, p + pos + n, d) ||
        !disk_name(&r.image, p + pos + n + d, b, 0) ||
        (description && (decode(p + pos + n + d + b + description - 2, 2) ||
                         !sc_display_name(&r.description, p + pos + n + d + b, description - 2))) ||
        used - pos - n - d - b - description < IdentityHeader)
        return ~0u;
    saved_service = r;
    return pos + n + d + b + description;
}
static unsigned load_service_record(const u8 *p, unsigned pos, unsigned used) {
    unsigned after = scan_service_record(p, pos, used);
    if (after == ~0u)
        fail("invalid service configuration", pos);
    return after;
}
