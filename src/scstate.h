// A scoped volume may carry a dedicated user-mode service. This is
// configuration only: neither process IDs, handles, running status nor
// authority to open or execute an image survive the broker lifetime.
typedef struct {
    Name name, display, image;
    unsigned start, error, bound;
} ScRecord;
static ScRecord saved_service;
enum { ScRecordHeader = 20, ScRecordBytes = ScRecordHeader + 6 * NameUnits };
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
    const Name *field[] = {&r->name, &r->display, &r->image};
    for (unsigned i = 0; i < 3; i++) {
        unsigned n = units(field[i]) * 2;
        if (!n || n >= 2 * NameUnits)
            fail("invalid service field", i);
        encode(h + 12 + i * 2, 2, n);
        memcpy(p + pos, field[i]->ch, n);
        pos += n;
    }
    return pos;
}
static unsigned scan_service_record(const u8 *p, unsigned pos, unsigned used) {
    if (pos > used)
        return ~0u;
    if (used - pos < 8 || decode(p + pos, 8) != decode(sc_marker, 8))
        return pos;
    if (!state_scope[0] || used - pos < ScRecordHeader)
        return ~0u;
    const u8 *h = p + pos;
    pos += ScRecordHeader;
    ScRecord r = {.start = decode(h + 8, 2), .error = decode(h + 10, 2)};
    r.bound = decode(h + 18, 2);
    unsigned n = decode(h + 12, 2), d = decode(h + 14, 2), b = decode(h + 16, 2);
    if ((r.start != 2 && r.start != 3) || r.error != 1 || r.bound > 1 ||
        (r.bound && (!archive_capacity || r.start != 2)) || n + d + b > used - pos ||
        !parse_units(&r.name, p + pos, n, 0) || !sc_display_name(&r.display, p + pos + n, d) ||
        !disk_name(&r.image, p + pos + n + d, b, 0) || used - pos - n - d - b < IdentityHeader)
        return ~0u;
    saved_service = r;
    return pos + n + d + b;
}
static unsigned load_service_record(const u8 *p, unsigned pos, unsigned used) {
    unsigned after = scan_service_record(p, pos, used);
    if (after == ~0u)
        fail("invalid service configuration", pos);
    return after;
}
