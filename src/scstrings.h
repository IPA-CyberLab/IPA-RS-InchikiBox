// Read guest strings once as UTF-16LE, including the ANSI API variants
// under the Japanese process profile. A counted name on IPC has no NUL.
static int sc_text(Message *m, u64 text, int wide) {
    if (!guest_text(&text, wide, m->data, 2 * (NameUnits - 1), &m->n))
        return 0;
    return m->n ? 1 : error(123);
}
static u64 sc_lookup_api(const u64 *a, int wide, int reverse) {
    if (!a[3])
        return error(87);
    unsigned capacity = load(a[3], 4);
    if (capacity && !a[2])
        return error(87);
    Message m = {.op = ScLookup, .value = a[0], .a = reverse};
    if (!sc_text(&m, a[1], wide) || !rpc(&m))
        return 0;
    if (!m.n || m.n >= 2 * NameUnits || (m.n & 1))
        fail("invalid service name reply", m.n);
    unsigned length = wide ? m.n / 2 : ansi_bytes(m.data, m.n, 0);
    // Both sizing and success report characters excluding the terminator.
    save(a[3], 4, length);
    if (capacity <= length)
        return error(122);
    return text_result(m.data, m.n, wide, a[2], capacity, 0) != 0;
}
// QUERY_SERVICE_CONFIG contains five Win64 pointers. SERVICE_DESCRIPTION
// contains one. The broker only sends relative offsets into a UTF-16 block.
// Convert the whole tail (including embedded NULs in dependencies) before
// calculating guest pointers, and write nothing until it fits.
static u64 sc_string_reply(Message *m, int description, int wide, u64 dest, unsigned capacity,
                           u64 required) {
    static const unsigned fields[] = {16, 24, 40, 48, 56};
    unsigned header = description ? 8 : 64;
    if (m->n < header || m->n > FileBytes || (m->n & 1) ||
        (m->n > header && decode(m->data + m->n - 2, 2)))
        fail("invalid service configuration length", m->n);
    if (description && (m->n > 8 + 2 * NameUnits || decode(m->data, 8) != (m->n == 8 ? 0 : 8)))
        fail("invalid service description", m->n);
    u8 *strings = m->data + header;
    for (unsigned i = 0; i < (description ? 1 : 5); i++) {
        u8 *field = m->data + (description ? 0 : fields[i]);
        u64 offset = decode(field, 8);
        if (!offset)
            continue;
        if (offset < header || (offset & 1) || offset > m->n - 2)
            fail("invalid service string offset", offset);
        if (!wide)
            offset = header + ansi_bytes(strings, offset - header, 0);
        encode(field, 8, dest + offset);
    }
    unsigned total = m->n;
    if (!wide) {
        unsigned n = ansi_bytes(strings, total - header, nls_work.bytes);
        if (n > total - header)
            fail("invalid service conversion length", n);
        memcpy(strings, nls_work.bytes, n);
        total = header + n;
    }
    if (capacity < total) {
        save(required, 4, total);
        return error(122);
    }
    if (!dest)
        return error(87);
    memcpy(access_at(dest, total, W), m->data, total);
    return 1;
}
