// No guest pointer or Linux atom table crosses the process boundary.
static u32 atom_output(Message *m, int wide, u64 dest, int capacity) {
    if (m->n > AtomBytes || (m->n & 1))
        fail("invalid atom reply", m->n);
    if (!dest || capacity <= 0)
        return error(87);
    unsigned room = capacity - 1, n = 0;
    u8 out[AtomBytes + 2];
    if (wide) {
        n = m->n / 2;
        if (n > room)
            n = room;
        memcpy(out, m->data, 2 * n);
    } else {
        // Never split a CP932 double-byte character.
        for (unsigned i = 0; i < m->n;) {
            unsigned used;
            u32 c = decode_utf16(m->data + i, (m->n - i) / 2, &used);
            u8 part[2];
            unsigned bytes = encode_sjis(c, part);
            if (!bytes) {
                part[0] = '?';
                bytes = 1;
            }
            if (bytes > room - n)
                break;
            memcpy(out + n, part, bytes);
            n += bytes;
            i += used * 2;
        }
    }
    unsigned width = wide ? 2 : 1;
    encode(out + width * n, width, 0);
    memcpy(access_at(dest, width * (n + 1), W), out, width * (n + 1));
    return n;
}
static u32 atom_api(unsigned id, const u64 *a) {
    int global = id == ApiGlobalAddAtomW || id == ApiGlobalAddAtomA || id == ApiGlobalFindAtomW ||
                 id == ApiGlobalFindAtomA || id == ApiGlobalGetAtomNameW ||
                 id == ApiGlobalGetAtomNameA || id == ApiGlobalDeleteAtom;
    int wide = id == ApiGlobalAddAtomW || id == ApiAddAtomW || id == ApiGlobalFindAtomW ||
               id == ApiFindAtomW || id == ApiGlobalGetAtomNameW || id == ApiGetAtomNameW;
    Message m = {.op = SessionAtom, .error = last_error};
    if (id == ApiGlobalDeleteAtom || id == ApiDeleteAtom) {
        m.a = AtomErase;
        m.b = (u16)a[0];
    } else if (id == ApiGetAtomNameW || id == ApiGetAtomNameA || id == ApiGlobalGetAtomNameW ||
               id == ApiGlobalGetAtomNameA) {
        m.a = AtomRead;
        m.b = (u16)a[0];
    } else {
        int add = id == ApiGlobalAddAtomW || id == ApiGlobalAddAtomA || id == ApiAddAtomW ||
                  id == ApiAddAtomA;
        m.a = add ? AtomAdd : AtomFind;
        if (a[0] <= 65535)
            m.b = a[0];
        else {
            u64 address = a[0];
            if (!guest_text(&address, wide, m.data, AtomBytes, &m.n))
                return 0;
            if (!m.n)
                return error(87);
        }
    }
    if (global)
        rpc(&m);
    else {
        u32 status = atom_operation(&m);
        if (status)
            return error(status);
    }
    if (m.a == AtomRead && m.value)
        return atom_output(&m, wide, a[1], (int)a[2]);
    return m.value;
}
